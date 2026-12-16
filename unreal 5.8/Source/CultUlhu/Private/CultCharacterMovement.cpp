#include "CultCharacterMovement.h"
#include "CultUlhuPlayerPawn.h"

void UCultCharacterMovement::ControlledCharacterMove(const FVector& InputVector,float DeltaTime) {
 TGuardValue<FVector> Input(JumpInput,InputVector);
 Super::ControlledCharacterMove(InputVector,DeltaTime);
}

void UCultCharacterMovement::MoveAutonomous(float ClientTimeStamp,float DeltaTime,uint8 CompressedFlags,const FVector& NewAccel) {
 FVector Accel=NewAccel;
 if(const auto* Pawn=Cast<ACultUlhuPlayerPawn>(CharacterOwner)) {
  const auto& Control=Pawn->ControlState();
  // Saved moves can predate a new lock. Filter on both server and replay.
  if(Control.Stop||Pawn->IsIncapacitated()) {
   CompressedFlags&=~FSavedMove_Character::FLAG_JumpPressed;
   Accel=FVector::ZeroVector;
   if(Control.Fear&&!Control.Stop&&!Control.Stun&&!Pawn->MatchDead())
    Accel=(Pawn->GetActorLocation()-Control.Origin).GetSafeNormal2D()*GetMaxAcceleration();
  }
 }
 TGuardValue<FVector> Input(JumpInput,Accel);
 Super::MoveAutonomous(ClientTimeStamp,DeltaTime,CompressedFlags,Accel);
}

bool UCultCharacterMovement::DoJump(bool bReplayingMoves,float DeltaTime) {
 if(const auto* Pawn=Cast<ACultUlhuPlayerPawn>(CharacterOwner))
  if(Pawn->ControlState().Stop||Pawn->IsIncapacitated()) return false;
 const bool Grounded=IsMovingOnGround();
 if(!Super::DoJump(bReplayingMoves,DeltaTime)) return false;
 const FVector Direction=JumpInput.GetSafeNormal2D();
 if(Grounded&&!Direction.IsNearlyZero()) {
  // A stair may have stopped ground velocity just before the jump.
  // Use the movement input carried by the saved move on both peers.
  const double LaunchSpeed=FMath::Max(Velocity.Size2D(),GetMaxSpeed()*.85);
  Velocity.X=Direction.X*LaunchSpeed;
  Velocity.Y=Direction.Y*LaunchSpeed;
 }
 return true;
}
