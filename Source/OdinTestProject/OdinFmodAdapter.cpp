// Fill out your copyright notice in the Description page of Project Settings.

#include "OdinFmodAdapter.h"
#include "fmod_studio.hpp"
#include "FMODStudioModule.h"
#include "odin.h"
#include "OdinFunctionLibrary.h"
#include "OdinAudio/OdinDecoder.h"
#include "OdinAudio/OdinSoundGenerator.h"
#include <Kismet/KismetMathLibrary.h>

void UOdinFmodAdapter::EnsureSoundGenerator()
{
	// Only ever called on the game thread before the channel exists, or when the generator already exists,
	// so the FMOD mixer thread never sees this pointer change.
	if (!SoundGenerator)
	{
		SoundGenerator = MakeShared<FOdinSoundGenerator, ESPMode::ThreadSafe>();
	}
}

void UOdinFmodAdapter::AssignOdinDecoder(UOdinDecoder* Decoder)
{
	if (nullptr == Decoder)
	{
		UE_LOG(LogTemp, Error, TEXT("OdinFmodAdapter[%s]: AssignOdinDecoder received nullptr"), *GetPathName());
		return;
	}

	EnsureSoundGenerator();
	this->PlaybackDecoder = Decoder;

	DecoderChannels = Decoder->bStereo ? 2 : 1;
	SoundGenerator->SetOdinDecoder(Decoder);
	bLoggedMissingDecoder.Store(false);
	bHasDecoder = true;

	const bool bHandleValid = Decoder->GetHandle().IsValid();
	UE_LOG(LogTemp, Warning,
		TEXT("OdinFmodAdapter[%s]: decoder assigned (Decoder=%s, HandleValid=%s, SampleRate=%d, Channels=%d, NetMode=%d)"),
		*GetPathName(), *Decoder->GetPathName(), bHandleValid ? TEXT("true") : TEXT("false"),
		Decoder->SampleRate, Decoder->bStereo ? 2 : 1, GetWorld() ? static_cast<int32>(GetWorld()->GetNetMode()) : -1);

	// The DSP runs at the FMOD mixer rate and does no resampling.
	if (FMOD::Studio::System* System = IFMODStudioModule::Get().GetStudioSystem(EFMODSystemContext::Runtime))
	{
		FMOD::System* CoreSystem = nullptr;
		int MixerRate = 0;
		if (System->getCoreSystem(&CoreSystem) == FMOD_OK && CoreSystem->getSoftwareFormat(&MixerRate, nullptr, nullptr) == FMOD_OK
			&& MixerRate != Decoder->SampleRate)
		{
			UE_LOG(LogTemp, Error,
				TEXT("OdinFmodAdapter[%s]: decoder sample rate %d differs from the FMOD mixer rate %d. Voice will play at the wrong pitch; create the decoder with %d."),
				*GetPathName(), Decoder->SampleRate, MixerRate, MixerRate);
		}
	}
}

void UOdinFmodAdapter::SetAttenuation(EFmodDspPan3dRolloffType InRolloffType, float InMinimumDistance, float InMaximumDistance, EFmodDspPan3dExtentMode InExtentMode, float InSoundSize, float InMinimumExtent, float InOutputGain)
{
	this->RolloffType = InRolloffType;
	this->MinimumDistance = InMinimumDistance;
	this->MaximumDistance = InMaximumDistance;
	this->ExtentMode = InExtentMode;
	this->SoundSize = InSoundSize;
	this->MinimumExtent = InMinimumExtent;
	this->OutputGain = InOutputGain;

	UpdateAttenuationSettings();

	Update3DPosition();
}

FMOD_RESULT UOdinFmodAdapter::OdinDSPReadCallback(FMOD_DSP_STATE* dsp_state, float* inbuffer, float* outbuffer, unsigned int length, int inchannels, int* outchannels)
{
	void* userdata;

	dsp_state->functions->getuserdata(dsp_state, &userdata);

	*outchannels = 1;

	UOdinFmodAdapter* instance = reinterpret_cast<UOdinFmodAdapter*>(userdata);

	return instance->dspreadcallback(dsp_state, outbuffer, length, inchannels);
}

void UOdinFmodAdapter::Update3DPosition()
{
	if (!Channel || !dsp_pan) return;

	FMOD_DSP_PARAMETER_3DATTRIBUTES_MULTI attrs = { 0 };

	FMOD_3D_ATTRIBUTES relattr = { 0 };

	FMOD_3D_ATTRIBUTES absattr = { 0 };

	if (GEngine == nullptr) return;

	UWorld* world = this->GetWorld();
	if (world == nullptr) return;

	ULocalPlayer* player = GEngine->GetGamePlayer(world, 0);
	if (player == nullptr) return;

	TObjectPtr<APlayerController> controller = player->PlayerController;
	if (controller == nullptr) return;

	// Same listener the FMOD plugin uses for all other FMOD sounds (usually the camera).
	FVector ListenerLocation, ListenerFront, ListenerRight;
	controller->GetAudioListenerPosition(ListenerLocation, ListenerFront, ListenerRight);
	const FVector ListenerUp = FVector::CrossProduct(ListenerFront, ListenerRight);
	const FVector ListenerVelocity = controller->GetPawn() ? controller->GetPawn()->GetVelocity() : FVector::ZeroVector;

	// The relative attributes are expressed in the listener's own coordinate frame, so panning follows listener rotation.
	auto ToListenerSpace = [&](const FVector& V)
	{
		return FVector(FVector::DotProduct(V, ListenerFront), FVector::DotProduct(V, ListenerRight), FVector::DotProduct(V, ListenerUp));
	};

	const FVector SourceForward = UKismetMathLibrary::GetForwardVector(this->GetComponentRotation());
	const FVector SourceUp = UKismetMathLibrary::GetUpVector(this->GetComponentRotation());

	relattr.position = ConvertUnrealToFmodVector(ToListenerSpace(this->GetComponentLocation() - ListenerLocation), 0.01f);
	relattr.velocity = ConvertUnrealToFmodVector(ToListenerSpace(this->GetComponentVelocity() - ListenerVelocity), 0.01f);
	relattr.forward = ConvertUnrealToFmodVector(ToListenerSpace(SourceForward));
	relattr.up = ConvertUnrealToFmodVector(ToListenerSpace(SourceUp));

	absattr.position = ConvertUnrealToFmodVector(this->GetComponentLocation(), 0.01f);
	absattr.velocity = ConvertUnrealToFmodVector(this->GetComponentVelocity(), 0.01f);
	absattr.forward = ConvertUnrealToFmodVector(SourceForward);
	absattr.up = ConvertUnrealToFmodVector(SourceUp);

	attrs.relative[0] = relattr;
	attrs.numlisteners = 1;
	attrs.absolute = absattr;

	dsp_pan->setParameterData(FMOD_DSP_PAN_3D_POSITION, &attrs, sizeof(FMOD_DSP_PARAMETER_3DATTRIBUTES_MULTI));
}

void UOdinFmodAdapter::UpdateAttenuationSettings()
{
	if (!dsp_pan) return;

	dsp_pan->setParameterInt(FMOD_DSP_PAN_3D_ROLLOFF, static_cast<int>(RolloffType));
	dsp_pan->setParameterFloat(FMOD_DSP_PAN_3D_MIN_DISTANCE, MinimumDistance);
	dsp_pan->setParameterFloat(FMOD_DSP_PAN_3D_MAX_DISTANCE, MaximumDistance);
	dsp_pan->setParameterInt(FMOD_DSP_PAN_3D_EXTENT_MODE, static_cast<int>(ExtentMode));
	dsp_pan->setParameterFloat(FMOD_DSP_PAN_3D_SOUND_SIZE, SoundSize);
	dsp_pan->setParameterFloat(FMOD_DSP_PAN_3D_MIN_EXTENT, MinimumExtent);
}

FMOD_VECTOR UOdinFmodAdapter::ConvertUnrealToFmodVector(FVector in, float scale)
{
	auto Out = FMOD_VECTOR();
	Out.x = in.Y * scale;
	Out.y = in.Z * scale;
	Out.z = in.X * scale;

	return Out;
}

void UOdinFmodAdapter::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Warning, TEXT("OdinFmodAdapter[%s]: BeginPlay (NetMode=%d)"), *GetPathName(),
		GetWorld() ? static_cast<int32>(GetWorld()->GetNetMode()) : -1);

	FMOD::Studio::System* System = IFMODStudioModule::Get().GetStudioSystem(EFMODSystemContext::Runtime);
	if (!System)
	{
		UE_LOG(LogTemp, Error, TEXT("OdinFmodAdapter[%s]: no FMOD Studio runtime system"), *GetPathName());
		return;
	}
	FMOD::System* CoreSystem = nullptr;
	System->getCoreSystem(&CoreSystem);

#if WITH_EDITOR
	IFMODStudioModule::Get().PreEndPIEEvent().AddUObject(this, &UOdinFmodAdapter::ReleaseFmodResources);
#endif

	// Must exist before the channel starts, so the mixer thread never sees it being created.
	EnsureSoundGenerator();

	FMOD_DSP_DESCRIPTION desc = { 0 };
	desc.read = OdinDSPReadCallback;
	desc.userdata = this;
	desc.numoutputbuffers = 1;
	desc.pluginsdkversion = FMOD_PLUGIN_SDK_VERSION;

	if (CoreSystem->createDSP(&desc, &mOdinDSP) != FMOD_OK)
	{
		UE_LOG(LogTemp, Error, TEXT("OdinFmodAdapter[%s]: failed to create Odin DSP"), *GetPathName());
		mOdinDSP = nullptr;
		return;
	}

	// Route the voice into its Studio bus so designers can mix and add effects to it in FMOD Studio.
	FMOD::ChannelGroup* OutputGroup = nullptr;
	if (!VoiceBusPath.IsEmpty())
	{
		if (System->getBus(TCHAR_TO_UTF8(*VoiceBusPath), &VoiceBus) == FMOD_OK && VoiceBus->lockChannelGroup() == FMOD_OK)
		{
			// The bus's channel group is created asynchronously; flush so it exists now.
			System->flushCommands();
			if (VoiceBus->getChannelGroup(&OutputGroup) != FMOD_OK)
			{
				OutputGroup = nullptr;
			}
		}
		else
		{
			VoiceBus = nullptr;
		}

		if (!OutputGroup)
		{
			UE_LOG(LogTemp, Warning, TEXT("OdinFmodAdapter[%s]: FMOD bus '%s' not found, routing voice to the master bus"),
				*GetPathName(), *VoiceBusPath);
		}
	}
	if (!OutputGroup)
	{
		CoreSystem->getMasterChannelGroup(&OutputGroup);
	}

	// Each peer plays on its own channel, mixed in alongside all other FMOD audio. Start paused until it's set up.
	if (CoreSystem->playDSP(mOdinDSP, OutputGroup, true, &Channel) != FMOD_OK)
	{
		UE_LOG(LogTemp, Error, TEXT("OdinFmodAdapter[%s]: failed to play Odin DSP"), *GetPathName());
		Channel = nullptr;
		return;
	}

	// Highest priority, so game sounds can't steal the voice channel.
	Channel->setPriority(0);

	if (bSpatialize && CoreSystem->createDSPByType(FMOD_DSP_TYPE_PAN, &dsp_pan) == FMOD_OK)
	{
		if (Channel->addDSP(FMOD_CHANNELCONTROL_DSP_HEAD, dsp_pan) == FMOD_OK)
		{
			// Set Pan Output to Stereo
			dsp_pan->setParameterInt(FMOD_DSP_PAN_MODE, (int)FMOD_DSP_PAN_MODE_SURROUND);

			// Set Pan Mode to full 3D Positional
			dsp_pan->setParameterFloat(FMOD_DSP_PAN_3D_PAN_BLEND, 1.0f);

			UpdateAttenuationSettings();
			Update3DPosition();
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("OdinFmodAdapter[%s]: failed to add pan DSP, voice plays non-positional"), *GetPathName());
			dsp_pan->release();
			dsp_pan = nullptr;
		}
	}

	Channel->setPaused(false);
}

void UOdinFmodAdapter::ReleaseFmodResources()
{
	if (Channel)
	{
		Channel->stop();
		Channel = nullptr;
	}
	if (dsp_pan)
	{
		dsp_pan->release();
		dsp_pan = nullptr;
	}
	if (mOdinDSP)
	{
		// release() synchronizes with the mixer, so the read callback won't run on this object afterwards.
		mOdinDSP->release();
		mOdinDSP = nullptr;
	}
	if (VoiceBus)
	{
		VoiceBus->unlockChannelGroup();
		VoiceBus = nullptr;
	}
}

void UOdinFmodAdapter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if WITH_EDITOR
	IFMODStudioModule::Get().PreEndPIEEvent().RemoveAll(this);
#endif
	ReleaseFmodResources();

	Super::EndPlay(EndPlayReason);
}

UOdinFmodAdapter::UOdinFmodAdapter()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UOdinFmodAdapter::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	Update3DPosition();

	// Keeps the decoder drained if FMOD stops pulling the channel (virtualized or paused). No-op otherwise.
	if (SoundGenerator && bHasDecoder)
	{
		SoundGenerator->CatchUpToRealTime();
	}
}

FMOD_RESULT UOdinFmodAdapter::dspreadcallback(FMOD_DSP_STATE* dsp_state, float* data, unsigned int datalen, int inchannels)
{
	if (!data)
		return FMOD_ERR_INVALID_PARAM;

	// Runs on the FMOD mixer thread: no UObject access here.
	if (!SoundGenerator || !bHasDecoder)
	{
		FMemory::Memzero(data, sizeof(float) * datalen);
		if (!bLoggedMissingDecoder.Exchange(true))
		{
			UE_LOG(LogTemp, Warning, TEXT("OdinFmodAdapter: DSP callback is active but no decoder is assigned (Frames=%u)"), datalen);
		}
		return FMOD_OK;
	}

	// The DSP outputs mono (the pan DSP spatializes it); a stereo decoder is downmixed.
	const int32 NumChannels = DecoderChannels;
	if (NumChannels == 1)
	{
		SoundGenerator->OnGenerateAudio(data, (int32)datalen);
		return FMOD_OK;
	}

	const int32 NumSamples = (int32)datalen * NumChannels;
	if (DecodeBuffer.Num() < NumSamples)
	{
		DecodeBuffer.SetNumUninitialized(NumSamples);
	}
	SoundGenerator->OnGenerateAudio(DecodeBuffer.GetData(), NumSamples);

	const float Scale = 1.0f / NumChannels;
	for (unsigned int Frame = 0; Frame < datalen; ++Frame)
	{
		float Sum = 0.0f;
		for (int32 Ch = 0; Ch < NumChannels; ++Ch)
		{
			Sum += DecodeBuffer[Frame * NumChannels + Ch];
		}
		data[Frame] = Sum * Scale;
	}

	return FMOD_OK;
}
