#include "cbase.h"
#include "weapon_whitephosphorusgrenade.h"

#include "basegrenade_shared.h"

#ifdef GAME_DLL
#include "neo_smokegrenade.h"
#endif

#ifdef CLIENT_DLL
#include "c_hl2mp_player.h"
#include "c_te_effect_dispatch.h"
#else
#include "hl2mp_player.h"
#include "te_effect_dispatch.h"
#include "grenade_frag.h"
#endif

#include "effect_dispatch_data.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar sv_neo_infinite_white_phosphorus_grenades("sv_neo_infinite_white_phosphorus_grenades", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "Should white phosphorus grenades use up ammo.", true, 0.0, true, 1.0);

IMPLEMENT_NETWORKCLASS_ALIASED(WeaponWhitePhosphorusGrenade, DT_WeaponWhitePhosphorusGrenade)

BEGIN_NETWORK_TABLE(CWeaponWhitePhosphorusGrenade, DT_WeaponWhitePhosphorusGrenade)
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA(CWeaponWhitePhosphorusGrenade)
END_PREDICTION_DATA()
#endif

NEO_IMPLEMENT_ACTTABLE(CWeaponWhitePhosphorusGrenade)

LINK_ENTITY_TO_CLASS(weapon_whitephoshporusgrenade, CWeaponWhitePhosphorusGrenade);

PRECACHE_WEAPON_REGISTER(weapon_whitephosphorusgrenade);

CWeaponWhitePhosphorusGrenade::CWeaponWhitePhosphorusGrenade()
{
}

extern ConVar sv_neo_grenade_fuse_timer;
void CWeaponWhitePhosphorusGrenade::ThrowGrenade(CNEO_Player* pPlayer, bool isAlive, CBaseEntity *pAttacker)
{
	if (!sv_neo_infinite_white_phosphorus_grenades.GetBool())
	{
		Assert(HasPrimaryAmmo());
		DecrementAmmo(pPlayer);
	}

#ifndef CLIENT_DLL
	QAngle angThrow = pPlayer->LocalEyeAngles();

	if (angThrow.x >= 0)
		// Below horizon
		angThrow.x = -10 + angThrow.x * ((90 + 10) / 90.0);
	else
		// Above horizon
		angThrow.x = -10 + angThrow.x * ((90 - 10) / 90.0);

	float flVel = (90 - angThrow.x) * 6;

	if (flVel > sv_neo_grenade_throw_intensity.GetFloat())
		flVel = sv_neo_grenade_throw_intensity.GetFloat();

	Vector vForward;
	AngleVectors(angThrow, &vForward, nullptr, nullptr);

	Vector vecSrc = pPlayer->GetAbsOrigin() + pPlayer->GetViewOffset();

	GetThrowPos(vForward, vecSrc);

	Vector vecThrow = vForward * flVel + pPlayer->GetAbsVelocity();

	CBaseGrenadeProjectile* pGrenade = NEOWhitephosphorusgrenade_Create(vecSrc, vec3_angle, vecThrow, AngularImpulse(600, random->RandomInt(-1200, 1200), 0), ((!(pPlayer->IsAlive()) || !isAlive) && pAttacker) ? pAttacker : pPlayer);

	if (pGrenade)
	{
		pGrenade->SetDamage(0);
		pGrenade->SetDamageRadius(0);
		pGrenade->SetDetonateTimerLength(sv_neo_grenade_fuse_timer.GetFloat());
	}
#endif

	// player "shoot" animation
	pPlayer->DoAnimationEvent(PLAYERANIMEVENT_ATTACK_PRIMARY);

	m_bRedraw = true;
}
