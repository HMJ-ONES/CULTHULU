#pragma once
#include "CoreMinimal.h"
#include "CultDagonPolicy.h"
namespace CultDagon {
inline FVector Extents(){return FVector(45,105,45);}
inline FQuat Rotation(FVector Direction) {
 const auto B=Basis({Direction.X,Direction.Y,Direction.Z});
 return FRotationMatrix::MakeFromXY(FVector(B.X[0],B.X[1],B.X[2]),FVector(B.Y[0],B.Y[1],B.Y[2])).ToQuat();
}
}
