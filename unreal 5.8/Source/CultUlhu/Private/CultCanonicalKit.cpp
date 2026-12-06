#include "CultCanonicalKit.h"
#include "CultPrimaryProfile.h"
#include "CultSecondaryProfile.h"
#include "CultCombatTuning.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "characters/CharacterDefParser.h"

bool CultCanonicalKit::IsReleased(const FString& Id)
{
#define CULT_RELEASE_CHARACTER(Value) if(Id==TEXT(Value)) return true;
#include "CultReleaseRoster.inl"
#undef CULT_RELEASE_CHARACTER
 return false;
}

bool CultCanonicalKit::Load(const FString& Id, cultulhu::CharacterDef& Out)
{
 // Gate before file access, including stale selections, bot configuration, and path traversal.
 if(!IsReleased(Id)) return false;
 FString Text;
 FString Path=FPaths::ProjectContentDir()/TEXT("CharacterDefinitions")/Id/TEXT("character.def");
#if WITH_EDITOR
 // Editing still reads the original source; packaged games use explicitly staged release kits.
 Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../assets/characters")/Id/TEXT("character.def"));
#endif
 if (!FFileHelper::LoadFileToString(Text, *Path)) { UE_LOG(LogTemp, Error, TEXT("Missing original character definition: %s"), *Path); return false; }
 auto Parsed = cultulhu::parseCharacterDef(TCHAR_TO_UTF8(*Text));
 if (!Parsed.ok) { UE_LOG(LogTemp, Error, TEXT("Invalid original kit %s: %s"), *Id, UTF8_TO_TCHAR(Parsed.error.c_str())); return false; }
 Out = std::move(Parsed.def);
 if(Id==TEXT("dagon")) {
  // Henrique's explicit leviathan/shell kit revision; shared by card and gameplay.
  Out.rAbility.id="leviathan_whip";Out.rAbility.name="Leviathan Whip";
  Out.rAbility.effectKind="leviathan_whip";Out.rAbility.cooldownSec=CultCombatTuning::WhipCooldown;
  Out.rAbility.effectPower=CultCombatTuning::WhipSeconds;Out.rAbility.staminaCost=0;
  Out.rAbility.flavor="12s living whip: LMB crack and7s poison; RMB alternating110-degree sweep and25% buildup.";
  Out.qAbility.id="abyssal_shell";Out.qAbility.name="Abyssal Shell";
  Out.qAbility.effectKind="shell_shield";Out.qAbility.cooldownSec=CultCombatTuning::ShellCooldown;
  Out.qAbility.effectPower=260;Out.qAbility.range=18;Out.qAbility.staminaCost=0;
  Out.qAbility.flavor="Vomit solid shell cover. Hold Left Ctrl to crouch behind it.";
 }
 return true;
}

FString CultCanonicalKit::Summary(const FString& Id)
{
 cultulhu::CharacterDef D;
 if (!Load(Id, D)) return TEXT("Original kit unavailable — cannot enter play.");
 auto Spell = [](const TCHAR* Key, const cultulhu::SpellDef& S) {
  FString Kind=UTF8_TO_TCHAR(S.effectKind.c_str()); Kind.ReplaceInline(TEXT("_"),TEXT(" "));
  if(Kind==TEXT("aoe damage")) Kind=TEXT("area damage");
  return FString::Printf(TEXT("%s: %s (%s, %.0fs cooldown)"),Key,UTF8_TO_TCHAR(S.name.c_str()),*Kind,S.cooldownSec);
 };
 return Spell(TEXT("Q"), D.qAbility) + TEXT("\n") + Spell(TEXT("F"), D.fAbility) + TEXT("\n") + Spell(TEXT("R"), D.rAbility)
  + FString::Printf(TEXT("\nRMB: %s | LMB: %s\nHP %.0f | Stamina %.0f"),
    CultSecondary::Find(D.id)?UTF8_TO_TCHAR(CultSecondary::Find(D.id)->Name):TEXT("Rock Guard / Domination"),CultPrimary::Find(Id).Name,D.maxHp,D.maxStamina);
}
