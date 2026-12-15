#include "cbase.h"
#include "particle_whitephosphorusgrenade.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_SERVERCLASS_ST(ParticleWhitephosphorusGrenade, DT_ParticleWhitephosphorusGrenade)
END_SEND_TABLE()

LINK_ENTITY_TO_CLASS( env_particlewhitephosphorusgrenade, ParticleWhitephosphorusGrenade );

BEGIN_DATADESC( ParticleWhitephosphorusGrenade )
END_DATADESC()

void ParticleWhitephosphorusGrenade::FillVolume()
{
	m_CurrentStage = 1;
	CollisionProp()->SetCollisionBounds( Vector( -50, -50, -50 ), Vector( 50, 50, 50 ) );
}
