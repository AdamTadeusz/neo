#ifndef NEO_WEAPON_WHITEPHOSPHORUSGRENADE_H
#define NEO_WEAPON_WHITEPHOSPHORUSGRENADE_H
#ifdef _WIN32
#pragma once
#endif

#include "weapon_smokegrenade.h"

#define GRENADE_RADIUS	4.0f // inches

#ifdef CLIENT_DLL
#define CWeaponWhitePhosphorusGrenade C_WeaponWhitePhosphorusGrenade
#endif

class CWeaponWhitePhosphorusGrenade : public CWeaponSmokeGrenade
{
	DECLARE_CLASS(CWeaponWhitePhosphorusGrenade, CWeaponSmokeGrenade);
public:
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

#ifdef GAME_DLL
	DECLARE_ACTTABLE();
#endif

	CWeaponWhitePhosphorusGrenade();

	NEO_WEP_BITS_UNDERLYING_TYPE WeaponIndex() const override { return NEO_WIDX_PHOSPHORUS_GRENADE; }
	virtual NEO_WEP_BITS_UNDERLYING_TYPE GetNeoWepBits(void) const { return NEO_WEP_PHOSPHORUS_GRENADE | NEO_WEP_THROWABLE; }

	void	ThrowGrenade(CNEO_Player* pPlayer, bool isAlive = true, CBaseEntity *pAttacker = NULL) override;

	CWeaponWhitePhosphorusGrenade(const CWeaponWhitePhosphorusGrenade& other);
};

#endif // NEO_WEAPON_SMOKEGRENADE_H
