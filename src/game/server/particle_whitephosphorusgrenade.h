#pragma once

#include "baseparticleentity.h"
#include "particle_smokegrenade.h"

#define PARTICLEWHITEPHOSPHORUSGRENADE_ENTITYNAME	"env_particlewhitephosphorusgrenade"

class ParticleWhitephosphorusGrenade : public ParticleSmokeGrenade
{
	DECLARE_DATADESC();
public:
	DECLARE_CLASS( ParticleWhitephosphorusGrenade, ParticleSmokeGrenade );
	DECLARE_SERVERCLASS();

	ParticleWhitephosphorusGrenade() {};
	
// ParticleSmokeGrenade
	// Tell the client entity to start filling the volume.
	void FillVolume() override;
};
