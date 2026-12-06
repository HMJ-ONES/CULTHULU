#pragma once
#include "Commandlets/Commandlet.h"
#include "CultModelAuditCommandlet.generated.h"

// Asset-only geometry preflight. No gameplay, viewport or screenshot.
UCLASS()
class CULTULHU_API UCultModelAuditCommandlet : public UCommandlet {
 GENERATED_BODY()
public:
 UCultModelAuditCommandlet();
 virtual int32 Main(const FString& Params) override;
};
