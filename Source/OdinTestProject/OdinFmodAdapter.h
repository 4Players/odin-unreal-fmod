// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "fmod_studio.hpp"
#include "Components/SceneComponent.h"
#include "OdinFmodAdapter.generated.h"

class FOdinSoundGenerator;
class UOdinDecoder;

UENUM(BlueprintType)
enum class EFmodDspPan3dRolloffType : uint8 {
	FMOD_DSP_PAN_3D_ROLLOFF_LINEARSQUARED UMETA(DisplayName = "Linear Squared"),
	FMOD_DSP_PAN_3D_ROLLOFF_LINEAR UMETA(DisplayName = "Linear"),
	FMOD_DSP_PAN_3D_ROLLOFF_INVERSE UMETA(DisplayName = "Inverse"),
	FMOD_DSP_PAN_3D_ROLLOFF_INVERSETAPERED UMETA(DisplayName = "Inverse Tapered"),
	FMOD_DSP_PAN_3D_ROLLOFF_CUSTOM UMETA(DisplayName = "Custom")
};

UENUM(BlueprintType)
enum class EFmodDspPan3dExtentMode : uint8 {
	FMOD_DSP_PAN_3D_EXTENT_MODE_AUTO UMETA(DisplayName = "Auto"),
	FMOD_DSP_PAN_3D_EXTENT_MODE_USER UMETA(DisplayName = "User"),
	FMOD_DSP_PAN_3D_EXTENT_MODE_OFF UMETA(DisplayName = "Off")
};

/**
 * Plays an ODIN voice through FMOD, positioned at this component.
 * Deactivating the component pauses the voice, activating it resumes it.
 */
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class ODINTESTPROJECT_API UOdinFmodAdapter : public USceneComponent
{
	GENERATED_BODY()

public:
	UOdinFmodAdapter();

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	virtual void Activate(bool bReset = false) override;

	virtual void Deactivate() override;

	/** Plays the given decoder's audio. Pass nullptr to detach the current decoder. The voice then plays silence. */
	UFUNCTION(BlueprintCallable, Category = "Odin|Sound")
	void AssignOdinDecoder(UOdinDecoder* Decoder);

	/**
	 * Velocity of the voice source in Unreal units per second, passed to FMOD every tick.
	 * By default the component's own velocity, or its owner's if the component has none (non-root components usually report zero).
	 * Override in C++ or Blueprints to supply a different velocity.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Odin|Sound")
	FVector GetVoiceVelocity() const;

	/**
	 * FMOD Studio bus the voice is routed into. Adapter will fall back to the master bus if the bus can't be found. Read in BeginPlay.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Sound")
	FString VoiceBusPath = TEXT("bus:/Voice");

	/** If true, audio is positioned in 3D at this component. If false, it plays non-positional (e.g. for radio). Read in BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Sound")
	bool bSpatialize = true;

	/** How the volume falls off between the minimum and maximum distance. Change at runtime with SetAttenuation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Attenuation")
	EFmodDspPan3dRolloffType RolloffType = EFmodDspPan3dRolloffType::FMOD_DSP_PAN_3D_ROLLOFF_LINEARSQUARED;

	/** Distance in meters (FMOD units, 1 m = 100 Unreal units) within which the voice plays at full volume. Change at runtime with SetAttenuation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Attenuation", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "Meters"))
	float MinimumDistance = 1.0f;

	/** Distance in meters (FMOD units, 1 m = 100 Unreal units) at which the attenuation stops. Change at runtime with SetAttenuation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Attenuation", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "Meters"))
	float MaximumDistance = 20.0f;

	/** How the voice's spread is calculated. Change at runtime with SetAttenuation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Attenuation")
	EFmodDspPan3dExtentMode ExtentMode = EFmodDspPan3dExtentMode::FMOD_DSP_PAN_3D_EXTENT_MODE_AUTO;

	/** Size of the voice source in meters, used when Extent Mode is User. Change at runtime with SetAttenuation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Attenuation", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "Meters"))
	float SoundSize = 0.0f;

	/** Minimum spread in degrees, used when Extent Mode is User. Change at runtime with SetAttenuation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Attenuation", meta = (ClampMin = "0.0", ClampMax = "360.0", UIMin = "0.0", UIMax = "360.0", Units = "Degrees"))
	float MinimumExtent = 0.0f;

	/** Linear volume of the voice channel, 0 (silent) to 1 (full). Applied whether or not the voice is spatialized. Change at runtime with SetAttenuation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Attenuation", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float OutputGain = 1.0f;

	UFUNCTION(BlueprintCallable, Category = "Odin|Sound")
	void SetAttenuation(EFmodDspPan3dRolloffType InRolloffType, float InMinimumDistance, float InMaximumDistance, EFmodDspPan3dExtentMode InExtentMode, float InSoundSize, float InMinimumExtent, float InOutputGain);

protected:

	UPROPERTY(BlueprintReadOnly, Category = "Odin|Sound")
	UOdinDecoder* PlaybackDecoder = nullptr;

	virtual FVector GetVoiceVelocity_Implementation() const;

private:
	static FMOD_RESULT OdinDSPReadCallback(FMOD_DSP_STATE* dsp_state, float* inbuffer, float* outbuffer, unsigned int length, int inchannels, int* outchannels);

	// Runs on the FMOD mixer thread.
	FMOD_RESULT dspreadcallback(FMOD_DSP_STATE* dsp_state, float* data, unsigned int datalen, int inchannels);

	TSharedPtr<FOdinSoundGenerator, ESPMode::ThreadSafe> SoundGenerator;
	TAtomic<bool> bLoggedMissingDecoder { false };
	TAtomic<bool> bHasDecoder { false };
	TAtomic<int32> DecoderChannels { 1 };
	// Mixer thread only: interleaved decoder output before the downmix to mono.
	TArray<float> DecodeBuffer;

	FMOD::DSP* dsp_pan = nullptr;
	FMOD::DSP* mOdinDSP = nullptr;

	// This peer's own FMOD channel, playing mOdinDSP into the voice bus.
	FMOD::Channel* Channel = nullptr;
	FMOD::Studio::Bus* VoiceBus = nullptr;

	void EnsureSoundGenerator();

	// Stops the channel and releases the DSPs. Called from EndPlay and, in the editor, before FMOD tears down its PIE system.
	void ReleaseFmodResources();

	// Pauses the channel while the component is inactive.
	void ApplyActiveState();

	void Update3DPosition();

	void UpdateAttenuationSettings();
};
