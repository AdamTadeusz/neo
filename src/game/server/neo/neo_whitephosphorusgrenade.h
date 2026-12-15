#ifndef NEO_WHITEPHOSPHORUSGRENADE_NEO_H
#define NEO_WHITEPHOSPHORUSGRENADE_NEO_H
#ifdef _WIN32
#pragma once
#endif

#include "cbase.h"
#include "sdk/sdk_basegrenade_projectile.h"
#include "neo/neo_smokegrenade.h"

#define NEO_WHITEPHOSHPORUS_GRENADE_MODEL "models/weapons/w_smokenade.mdl"

class CNEOGrenadeWhitephosphorus: public CNEOGrenadeSmoke
{
	DECLARE_CLASS(CNEOGrenadeWhitephosphorus, CNEOGrenadeSmoke);
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

public:
	virtual void	Detonate(void);
	virtual void	Explode(trace_t* pTrace, int bitsDamageType) { Assert(false); }

	void	Spawn(void);
	int		OnTakeDamage(const CTakeDamageInfo& inputInfo);

private:
	void SetupParticles(size_t number);

private:
	Vector m_lastPos;
};

CBaseGrenadeProjectile* NEOWhitephosphorusgrenade_Create(const Vector& position, const QAngle& angles, const Vector& velocity,
	const AngularImpulse& angVelocity, CBaseEntity* pOwner);

bool NEOSmokegrenade_WasPunted(const CBaseEntity* pEntity);

#endif // NEO_SMOKEGRENADE_NEO_H