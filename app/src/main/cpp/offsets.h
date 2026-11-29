#pragma once
#include <stdint.h>

// PUBG Mobile 4.7.0 — x64 libUE4.so
// отправная точка. если крашится — перепроверь через UE4Dumper для твоего билда.
namespace OFF {
    constexpr uint64_t GWorld           = 0x0F2A100; // UWorld**
    constexpr uint64_t PersistentLevel  = 0x30;      // UWorld->PersistentLevel
    constexpr uint64_t Actors           = 0x2E0;     // ULevel->Actors (TArray<AActor*>)
    constexpr uint64_t LocalPlayers     = 0x38;      // UWorld->OwningGameInstance->LocalPlayers
    constexpr uint64_t PlayerController = 0x30;      // LocalPlayers[0]->PlayerController
    constexpr uint64_t AcknowledgedPawn = 0x2C8;     // PlayerController->AcknowledgedPawn
    constexpr uint64_t PlayerCamera     = 0x3A8;     // PlayerController->PlayerCameraManager
    constexpr uint64_t CameraCache      = 0x1A0;     // CameraManager->CameraCachePrivate
    constexpr uint64_t RootComponent    = 0x1B0;     // AActor->RootComponent
    constexpr uint64_t RelativeLocation = 0x150;     // USceneComponent->RelativeLocation
    constexpr uint64_t CharacterMovement= 0x2C0;     // ACharacter->CharacterMovement
    constexpr uint64_t bIsCrouched      = 0x2B8;     // ACharacter->bIsCrouched
    constexpr uint64_t MaxCrouchSpeed   = 0x238;     // UCharacterMovementComponent->MaxWalkSpeedCrouched
}
