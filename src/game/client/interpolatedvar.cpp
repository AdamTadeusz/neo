//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "interpolatedvar.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// warning C4660: template-class specialization 'CInterpolatedVar<float>' is already instantiated
#pragma warning( disable : 4660 )

template class CInterpolatedVar<float>;
template class CInterpolatedVar<Vector>;
template class CInterpolatedVar<QAngle>;
template class CInterpolatedVar<C_AnimationLayer>;


CInterpolationContext *CInterpolationContext::s_pHead = NULL;
bool CInterpolationContext::s_bAllowExtrapolation = false;
float CInterpolationContext::s_flLastTimeStamp = 0;

float g_flLastPacketTimestamp = 0;


ConVar cl_extrapolate_amount( "cl_extrapolate_amount", "0.25", FCVAR_CHEAT, "Set how many seconds the client will extrapolate entities for." );

// NEO debug instrumentation for the remote-player animation jitter investigation.
ConVar neo_debug_jitter( "neo_debug_jitter", "0", FCVAR_CHEAT,
	"0=off, 1=warn when an interpolation sample is latched with a changetime older than the history head, 2=also per-frame player dumps (see neo_debug_jitter_ent), 3=also draw-boundary dumps (stored pose params + anim write stamp at DrawModel) and bone-setup timeline (SetupBones) for the debugged ent." );
ConVar neo_debug_jitter_ent( "neo_debug_jitter_ent", "-1", FCVAR_CHEAT,
	"Entindex to per-frame dump with neo_debug_jitter >= 2 (-1 = all players)." );

