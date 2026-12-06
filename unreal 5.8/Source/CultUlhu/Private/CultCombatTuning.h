#pragma once
namespace CultCombatTuning {
constexpr float PlayerProjectileDamage=1.42f,PlayerMeleeDamage=1.50f;
// Shub's current source cannon20000 * existing1.70 =34000cm/s is the reference.
// Keep some variation, physical flight, original windups and travel falloff.
constexpr float PlayerProjectileSpeed(float Source) {
 const float Near=17000.f+Source*.15f;
 return Source<=0?Source:Near<18000.f?18000.f:Near>21000.f?21000.f:Near;
}
constexpr float MeleeReachFactor=.95f;
constexpr float MeleeExtensionFactor=.35f;
constexpr float WhipSeconds=12.f,WhipCooldown=24.f,ShellCooldown=18.f;
constexpr float WhipReach=5200.f,CrackRadius=850.f,SideHalfAngle=55.f;
constexpr float CrackDamage=18.f,SideDamage=28.f,PoisonDamage=8.f;
constexpr int PoisonTicks=7,BuildupHits=4;
}
