# Odin to Fmod Adapter for Unreal Engine

This Unreal Engine sample project shows how to implement and use a class that passes the [Odin Voice Chat](https://docs.4players.io/voice/unreal/)'s data to the [FMOD Audio Engine](https://www.fmod.com/docs/2.03/unreal/welcome.html).

![FMOD and Odin](/Documentation/fmod_with_odin_header.jpg)

## Pre-requisities
[Odin V1 Fmod Adapter Branch](https://github.com/4Players/odin-unreal-fmod/tree/v1) or [Odin V2 Fmod Adapter Branch](https://github.com/4Players/odin-unreal-fmod/tree/v2)

To be able to use the project you will need to have access to FMOD Studio and their Unreal Plugin. You can get them [here](https://www.fmod.com/download#fmodforunreal). Copy the content of the downloaded zip file into the Plugins folder of the project.
Also you will need to install the Odin Voice Chat Plugin for Unreal, available [here](https://github.com/4Players/odin-sdk-unreal/releases) or in the [Unreal Marketplace](https://www.unrealengine.com/marketplace/en-US/product/4players-odin-sdk). This also needs to be copied to the Plugins folder.

In order to fully understand the sample and the code feel free to visit our [detailed integration guide](https://docs.4players.io/voice/unreal/guides/odin-fmod-unreal/).

## Quick Start

The class is implemented in [this header](/Source/OdinTestProject/OdinFmodAdapter.h) and [this source file](/Source/OdinTestProject/OdinFmodAdapter.cpp). Add it as a component to the actor that represents the speaking peer, usually that peer's character. The voice plays from the component's position and is heard by the same listeners the FMOD plugin uses for all other FMOD sounds. See the `Content/OdinContent/Blueprints/BP_OdinCharacter.uasset` in the sample project for reference. The `Content/OdinContent/Blueprints/C_OdinClient.uasset` blueprint showcases how to start passing incoming Voice Chat streams to FMOD using the provided adapter-class.

## Usage Notes

- Attenuation distances are in meters, the units FMOD uses (1 m = 100 Unreal units). Change them at runtime with `SetAttenuation`.
- `OutputGain` sets the voice volume from 0 (silent) to 1 (full).
- Deactivating the component pauses the voice, and activating it resumes it.
- `AssignOdinDecoder(nullptr)` detaches the current decoder. The voice then plays silence.
- Override `GetVoiceVelocity` in C++ or Blueprints to supply your own velocity.
