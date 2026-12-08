// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "fmod_studio.hpp"
#include "Components/SceneComponent.h"
#include "OdinFmodEventAdapter.generated.h"

class UFMODEvent;
class UOdinDecoder;
struct FOdinFmodDecoderPlayback;

/**
 * Plays an ODIN voice through an FMOD Studio event that contains a programmer instrument.
 * The event is authored in FMOD Studio.
 * Compared to UOdinFmodAdapter the voice is delayed by the stream buffer (StreamBufferMs) in addition to the usual FMOD output latency.
 */
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class ODINTESTPROJECT_API UOdinFmodEventAdapter : public USceneComponent
{
	GENERATED_BODY()

public:
	UOdinFmodEventAdapter();

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	virtual void Activate(bool bReset = false) override;

	virtual void Deactivate() override;

	/** Plays the given decoder's audio. Pass nullptr to detach the current decoder. The voice then plays silence. */
	UFUNCTION(BlueprintCallable, Category = "Odin|Sound")
	void AssignOdinDecoder(UOdinDecoder* Decoder);

	/** Sets a parameter of the voice event. The value is also stored in Parameters and applied again if the event restarts. */
	UFUNCTION(BlueprintCallable, Category = "Odin|Sound")
	void SetParameter(FName Name, float Value);

	/**
	 * Velocity of the voice source in Unreal units per second, passed to FMOD every tick.
	 * By default the component's own velocity, or its owner's if the component has none (non-root components usually report zero).
	 * Override in C++ or Blueprints to supply a different velocity.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Odin|Sound")
	FVector GetVoiceVelocity() const;

	/** FMOD Studio event to play the voice with. It needs a programmer instrument that keeps playing, e.g. on the action sheet. Read in BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Sound")
	TObjectPtr<UFMODEvent> Event;

	/** Initial values for event parameters, applied when the event starts. Change at runtime with SetParameter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Sound")
	TMap<FName, float> Parameters;

	/**
	 * Size of the FMOD stream buffer in milliseconds. This adds directly to the voice latency.
	 * Smaller values lower the latency but can cause dropouts under load, so increase value slightly if you experience audio issues. Read when the event starts.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odin|Sound", meta = (ClampMin = "10", ClampMax = "200", UIMin = "10", UIMax = "200", ForceUnits = "Milliseconds"))
	int32 StreamBufferMs = 40;

protected:

	UPROPERTY(BlueprintReadOnly, Category = "Odin|Sound")
	UOdinDecoder* PlaybackDecoder = nullptr;

	virtual FVector GetVoiceVelocity_Implementation() const;

private:
	static FMOD_RESULT F_CALL EventCallback(FMOD_STUDIO_EVENT_CALLBACK_TYPE Type, FMOD_STUDIO_EVENTINSTANCE* Event, void* Parameters);

	static FMOD_RESULT F_CALL PcmReadCallback(FMOD_SOUND* Sound, void* Data, unsigned int DataLength);

	// State shared with FMOD's threads.
	TSharedPtr<FOdinFmodDecoderPlayback, ESPMode::ThreadSafe> Playback;

	FMOD::Studio::EventInstance* Instance = nullptr;

	void EnsurePlayback();

	void StartEvent();

	// Stops and releases the event. Called from EndPlay and, in the editor, before FMOD tears down its PIE system.
	void ReleaseEvent();

	// Pauses the event while the component is inactive.
	void ApplyActiveState();

	void Update3DAttributes();
};
