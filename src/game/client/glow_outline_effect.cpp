//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Functionality to render a glowing outline around client renderable objects.
//
//===============================================================================

#include "cbase.h"
#include "glow_outline_effect.h"
#include "model_types.h"
#include "shaderapi/ishaderapi.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "view_shared.h"
#include "viewpostprocess.h"
#ifdef NEO
#include "neo_gamerules.h"
#include "neo_player_shared.h"
#endif // NEO

#define FULL_FRAME_TEXTURE "_rt_FullFrameFB"

#ifdef GLOWS_ENABLE

#ifdef NEO
ConVar glow_outline_effect_enable("glow_outline_effect_enable", "1", FCVAR_ARCHIVE, "Enable entity outline glow effects.", 
	[](IConVar* var [[maybe_unused]], const char* pOldValue [[maybe_unused]], float flOldValue [[maybe_unused]])
	{
		C_NEO_Player* pLocalPlayer = C_NEO_Player::GetLocalNEOPlayer();
		if (pLocalPlayer) {
			pLocalPlayer->UpdateGlowEffects(pLocalPlayer->GetTeamNumber());
		}
	}
);

ConVar glow_outline_effect_width( "glow_outline_effect_width", "1.0", FCVAR_ARCHIVE, "Width of glow outline effect.", true, 0.f, false, 0.f);
ConVar glow_outline_effect_alpha( "glow_outline_effect_alpha", "0.5", FCVAR_ARCHIVE, "Alpha of glow outline effect.", true, 0.f, true, 1.f);
ConVar glow_outline_effect_center_alpha("glow_outline_effect_center_alpha", "0.1", FCVAR_ARCHIVE, "Opacity of the part of the glow effect drawn on top of the player model when obstructed", true, 0.f, true, 1.f);
ConVar glow_outline_effect_textured_center_alpha("glow_outline_effect_textured_center_alpha", "0.2", FCVAR_ARCHIVE, "Opacity of the part of the glow effect drawn on top of the player model when cloaked", true, 0.f, true, 1.f);
ConVar cl_neo_hud_context_hint_highlight_object("cl_neo_hud_context_hint_highlight_object", "1", FCVAR_ARCHIVE, "Highlight interactible object", true, 0.f, true, 1.f,
	[](IConVar* var, const char* pOldValue, float flOldValue)->void{
		if (!cl_neo_hud_context_hint_highlight_object.GetBool())
			g_GlowObjectManager.ClearUseItemObject();
		return;
	});
ConVar cl_neo_hud_context_hint_highlight_player("cl_neo_hud_context_hint_highlight_player", "1", FCVAR_ARCHIVE, "Highlight interactible players", true, 0.f, true, 1.f,
	[](IConVar* var, const char* pOldValue, float flOldValue)->void{
		if (!cl_neo_hud_context_hint_highlight_player.GetBool())
			g_GlowObjectManager.ClearUseItemPlayer();
		return;
	});
#else
ConVar glow_outline_effect_enable( "glow_outline_effect_enable", "0", 0, "Enable entity outline glow effects.");
ConVar glow_outline_effect_width( "glow_outline_width", "10.0f", FCVAR_CHEAT, "Width of glow outline effect in screen space." );
#endif // NEO

extern bool g_bDumpRenderTargets; // in viewpostprocess.cpp
extern int ScreenTransform( const Vector& point, Vector& screen ); // in view_scene.cpp

#ifdef NEO
// The red health fill's opacity lives in the dev/glow_health_fill texture's alpha channel
// (see its VMT, which is $translucent), not in a render-context blend: the shader's blend
// type comes from EvaluateBlendRequirements, which only blends when the texture actually
// carries alpha (TextureIsTranslucent). A hand-built VTF must therefore set
// TEXTUREFLAGS_EIGHTBITALPHA in its header flags - without it the material system treats
// the texture as alpha-less and the fill draws fully opaque no matter what the pixels say.
// Bump the VTF's alpha (and keep the flag set) to make the fill stronger.
#endif // NEO

CGlowObjectManager g_GlowObjectManager;

struct ShaderStencilState_t
{
	bool m_bEnable;
	StencilOperation_t m_FailOp;
	StencilOperation_t m_ZFailOp;
	StencilOperation_t m_PassOp;
	StencilComparisonFunction_t m_CompareFunc;
	int m_nReferenceValue;
	uint32 m_nTestMask;
	uint32 m_nWriteMask;

	ShaderStencilState_t()
	{
		m_bEnable = false;
		m_PassOp = m_FailOp = m_ZFailOp = STENCILOPERATION_KEEP;
		m_CompareFunc = STENCILCOMPARISONFUNCTION_ALWAYS;
		m_nReferenceValue = 0;
		m_nTestMask = m_nWriteMask = 0xFFFFFFFF;
	}

	void SetStencilState( CMatRenderContextPtr &pRenderContext  )
	{
		pRenderContext->SetStencilEnable( m_bEnable );
		pRenderContext->SetStencilFailOperation( m_FailOp );
		pRenderContext->SetStencilZFailOperation( m_ZFailOp );
		pRenderContext->SetStencilPassOperation( m_PassOp );
		pRenderContext->SetStencilCompareFunction( m_CompareFunc );
		pRenderContext->SetStencilReferenceValue( m_nReferenceValue );
		pRenderContext->SetStencilTestMask( m_nTestMask );
		pRenderContext->SetStencilWriteMask( m_nWriteMask );
	}
};

void CGlowObjectManager::RenderGlowEffects( const CViewSetup *pSetup, int nSplitScreenSlot )
{
	if ( g_pMaterialSystemHardwareConfig->SupportsPixelShaders_2_0() )
	{
#ifdef NEO
		if ( glow_outline_effect_enable.GetBool() || cl_neo_hud_context_hint_highlight_object.GetBool() || cl_neo_hud_context_hint_highlight_player.GetBool() )
#else
		if ( glow_outline_effect_enable.GetBool() )
#endif // NEO
		{
			CMatRenderContextPtr pRenderContext( materials );

			int nX, nY, nWidth, nHeight;
			pRenderContext->GetViewport( nX, nY, nWidth, nHeight );

			PIXEvent _pixEvent( pRenderContext, "EntityGlowEffects" );
#ifdef NEO
			ApplyEntityGlowEffects(pSetup, nSplitScreenSlot, pRenderContext, 0.f, nX, nY, nWidth, nHeight);
			ApplyPlayerHealthFills( pRenderContext, nSplitScreenSlot, nWidth, nHeight );
#else
			ApplyEntityGlowEffects( pSetup, nSplitScreenSlot, pRenderContext, glow_outline_effect_width.GetFloat(), nX, nY, nWidth, nHeight );
#endif
		}
	}
}

static void SetRenderTargetAndViewPort( ITexture *rt, int w, int h )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->SetRenderTarget(rt);
	pRenderContext->Viewport(0,0,w,h);
}

void CGlowObjectManager::RenderGlowModels( const CViewSetup *pSetup, int nSplitScreenSlot, CMatRenderContextPtr &pRenderContext )
{
	//==========================================================================================//
	// This renders solid pixels with the correct coloring for each object that needs the glow.	//
	// After this function returns, this image will then be blurred and added into the frame	//
	// buffer with the objects stenciled out.													//
	//==========================================================================================//
	pRenderContext->PushRenderTargetAndViewport();

	// Save modulation color and blend
	Vector vOrigColor;
	render->GetColorModulation( vOrigColor.Base() );
	float flOrigBlend = render->GetBlend();

	// Get pointer to FullFrameFB
	ITexture *pRtFullFrame = NULL;
	pRtFullFrame = materials->FindTexture( FULL_FRAME_TEXTURE, TEXTURE_GROUP_RENDER_TARGET );

	SetRenderTargetAndViewPort( pRtFullFrame, pSetup->width, pSetup->height );

	pRenderContext->ClearColor3ub( 0, 0, 0 );
	pRenderContext->ClearBuffers( true, false, false );

	// Set override material for glow color
	IMaterial *pMatGlowColor = NULL;

	pMatGlowColor = materials->FindMaterial( "dev/glow_color", TEXTURE_GROUP_OTHER, true );
#ifndef NEO
	g_pStudioRender->ForcedMaterialOverride( pMatGlowColor );
#endif

	ShaderStencilState_t stencilState;
	stencilState.m_bEnable = false;
	stencilState.m_nReferenceValue = 0;
	stencilState.m_nTestMask = 0xFF;
	stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_ALWAYS;
	stencilState.m_PassOp = STENCILOPERATION_KEEP;
	stencilState.m_FailOp = STENCILOPERATION_KEEP;
	stencilState.m_ZFailOp = STENCILOPERATION_KEEP;

	stencilState.SetStencilState( pRenderContext );

	//==================//
	// Draw the objects //
	//==================//
	for ( int i = 0; i < m_GlowObjectDefinitions.Count(); ++ i )
	{
		if ( m_GlowObjectDefinitions[i].IsUnused() || !m_GlowObjectDefinitions[i].ShouldDraw( nSplitScreenSlot ) )
			continue;

#ifdef NEO
		if ( i != m_GlowObjectDefinitions.Count() - 1 && useItem.m_hEntity.IsValid() && useItem.m_hEntity == m_GlowObjectDefinitions[i].m_hEntity)
			continue;

		// DrawModel can call ForcedMaterialOverride also
		g_pStudioRender->ForcedMaterialOverride(pMatGlowColor);
		Vector4D vGlowColor = m_GlowObjectDefinitions[i].GetGlowDrawColor();
		render->SetBlend( vGlowColor[3] );
#else
		render->SetBlend( m_GlowObjectDefinitions[i].m_flGlowAlpha );
		Vector vGlowColor = m_GlowObjectDefinitions[i].m_vGlowColor * m_GlowObjectDefinitions[i].m_flGlowAlpha;
#endif
		render->SetColorModulation( &vGlowColor[0] ); // This only sets rgb, not alpha

		m_GlowObjectDefinitions[i].DrawModel();
	}

	if ( g_bDumpRenderTargets )
	{
		DumpTGAofRenderTarget( pSetup->width, pSetup->height, "GlowModels" );
	}

	g_pStudioRender->ForcedMaterialOverride( NULL );
	render->SetColorModulation( vOrigColor.Base() );
	render->SetBlend( flOrigBlend );
	
	ShaderStencilState_t stencilStateDisable;
	stencilStateDisable.m_bEnable = false;
	stencilStateDisable.SetStencilState( pRenderContext );

	pRenderContext->PopRenderTargetAndViewport();
}

void CGlowObjectManager::ApplyEntityGlowEffects( const CViewSetup *pSetup, int nSplitScreenSlot, CMatRenderContextPtr &pRenderContext, float flBloomScale, int x, int y, int w, int h )
{
	//=======================================================//
	// Render objects into stencil buffer					 //
	//=======================================================//
	// Set override shader to the same simple shader we use to render the glow models
	IMaterial *pMatGlowColor = materials->FindMaterial( "dev/glow_color", TEXTURE_GROUP_OTHER, true );
	g_pStudioRender->ForcedMaterialOverride( pMatGlowColor );

	ShaderStencilState_t stencilStateDisable;
	stencilStateDisable.m_bEnable = false;
	float flSavedBlend = render->GetBlend();

	// Set alpha to 0 so we don't touch any color pixels
	render->SetBlend( 0.0f );
	pRenderContext->OverrideDepthEnable( true, false );

	int iNumGlowObjects = 0;

#ifdef NEO
	constexpr int INVALID_USEELEMENT_INDEX = -1;
	int useElementIndex = INVALID_USEELEMENT_INDEX;
	if (useItem.m_hEntity.IsValid())
	{
		useElementIndex = m_GlowObjectDefinitions.AddToTail(useItem);
	}
#endif // NEO
	for ( int i = 0; i < m_GlowObjectDefinitions.Count(); ++ i )
	{
		if ( m_GlowObjectDefinitions[i].IsUnused() || !m_GlowObjectDefinitions[i].ShouldDraw( nSplitScreenSlot ) )
			continue;

#ifdef NEO
		if (i != useElementIndex && useItem.m_hEntity == m_GlowObjectDefinitions[i].m_hEntity)
			continue;
#endif // NEO

		if ( m_GlowObjectDefinitions[i].m_bRenderWhenOccluded || m_GlowObjectDefinitions[i].m_bRenderWhenUnoccluded )
		{
			if ( m_GlowObjectDefinitions[i].m_bRenderWhenOccluded && m_GlowObjectDefinitions[i].m_bRenderWhenUnoccluded )
			{
				ShaderStencilState_t stencilState;
				stencilState.m_bEnable = true;
				stencilState.m_nReferenceValue = 1;
#ifdef NEO
				if (m_GlowObjectDefinitions[i].m_bUseTexturedHighlight)
				{
					stencilState.m_nReferenceValue += NEO_GLOW_CLOAKED;
				}
				stencilState.m_nWriteMask = 1 + NEO_GLOW_CLOAKED;
#endif // NEO
				stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_ALWAYS;
				stencilState.m_PassOp = STENCILOPERATION_REPLACE;
				stencilState.m_FailOp = STENCILOPERATION_KEEP;
				stencilState.m_ZFailOp = STENCILOPERATION_REPLACE;

				stencilState.SetStencilState( pRenderContext );

				m_GlowObjectDefinitions[i].DrawModel();
			}
			else if ( m_GlowObjectDefinitions[i].m_bRenderWhenOccluded )
			{
				ShaderStencilState_t stencilState;
				stencilState.m_bEnable = true;
#ifdef NEO
				stencilState.m_nReferenceValue = NEO_GLOW_OBSTRUCTED;
#else
				stencilState.m_nReferenceValue = 1;
#endif // NEO
#ifdef NEO
				if (m_GlowObjectDefinitions[i].m_bUseTexturedHighlight)
				{
					stencilState.m_nReferenceValue += NEO_GLOW_CLOAKED;
				}
				stencilState.m_nWriteMask = NEO_GLOW_OBSTRUCTED + NEO_GLOW_CLOAKED;
#endif // NEO
				stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_ALWAYS;
				stencilState.m_PassOp = STENCILOPERATION_KEEP;
				stencilState.m_FailOp = STENCILOPERATION_KEEP;
				stencilState.m_ZFailOp = STENCILOPERATION_REPLACE;

				stencilState.SetStencilState( pRenderContext );
				
				m_GlowObjectDefinitions[i].DrawModel();
			}
			else if ( m_GlowObjectDefinitions[i].m_bRenderWhenUnoccluded )
			{
				ShaderStencilState_t stencilState;
				stencilState.m_bEnable = true;
				stencilState.m_nReferenceValue = 2;
				stencilState.m_nTestMask = 0x1;
				stencilState.m_nWriteMask = 0x3;
				stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_EQUAL;
				stencilState.m_PassOp = STENCILOPERATION_INCRSAT;
				stencilState.m_FailOp = STENCILOPERATION_KEEP;
				stencilState.m_ZFailOp = STENCILOPERATION_REPLACE;

				stencilState.SetStencilState( pRenderContext );
				
				m_GlowObjectDefinitions[i].DrawModel();
			}
		}

		iNumGlowObjects++;
	}

	// Need to do a 2nd pass to warm stencil for objects which are rendered only when occluded
	for ( int i = 0; i < m_GlowObjectDefinitions.Count(); ++ i )
	{
		if ( m_GlowObjectDefinitions[i].IsUnused() || !m_GlowObjectDefinitions[i].ShouldDraw( nSplitScreenSlot ) )
			continue;
		
#ifdef NEO
		if (i != useElementIndex && useItem.m_hEntity == m_GlowObjectDefinitions[i].m_hEntity)
			continue;
#endif // NEO

		if ( m_GlowObjectDefinitions[i].m_bRenderWhenOccluded && !m_GlowObjectDefinitions[i].m_bRenderWhenUnoccluded )
		{
			ShaderStencilState_t stencilState;
			stencilState.m_bEnable = true;
#ifdef NEO
			stencilState.m_nReferenceValue = NEO_GLOW_NOTOBSTRUCTED;
#else
			stencilState.m_nReferenceValue = 2;
#endif // NEO
#ifdef NEO
			if (m_GlowObjectDefinitions[i].m_bUseTexturedHighlight)
			{
				stencilState.m_nReferenceValue += NEO_GLOW_CLOAKED;
			}
			stencilState.m_nWriteMask = NEO_GLOW_OBSTRUCTED + NEO_GLOW_NOTOBSTRUCTED + NEO_GLOW_CLOAKED;
#endif // NEO
			stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_ALWAYS;
			stencilState.m_PassOp = STENCILOPERATION_REPLACE;
			stencilState.m_FailOp = STENCILOPERATION_KEEP;
			stencilState.m_ZFailOp = STENCILOPERATION_KEEP;
			stencilState.SetStencilState( pRenderContext );
			
			m_GlowObjectDefinitions[i].DrawModel();
		}
	}

	pRenderContext->OverrideDepthEnable( false, false );
	render->SetBlend( flSavedBlend );
	stencilStateDisable.SetStencilState( pRenderContext );
	g_pStudioRender->ForcedMaterialOverride( NULL );

	// If there aren't any objects to glow, don't do all this other stuff
	// this fixes a bug where if there are glow objects in the list, but none of them are glowing,
	// the whole screen blooms.
	if ( iNumGlowObjects <= 0 )
#ifdef NEO
	{
		if (useElementIndex != INVALID_USEELEMENT_INDEX)
		{
			m_GlowObjectDefinitions.Remove(useElementIndex);
		}
		return;
	}
#else
		return;
#endif // NEO

	//=============================================
	// Render the glow colors to _rt_FullFrameFB 
	//=============================================
	{
		PIXEvent pixEvent( pRenderContext, "RenderGlowModels" );
		RenderGlowModels( pSetup, nSplitScreenSlot, pRenderContext );
	}
#ifdef NEO
	if (useElementIndex != INVALID_USEELEMENT_INDEX)
	{
		m_GlowObjectDefinitions.Remove(useElementIndex);
	}
#endif // NEO
	
	// Get viewport
#ifndef NEO
	int nSrcWidth = pSetup->width;
	int nSrcHeight = pSetup->height;
#endif // NEO
	int nViewportX, nViewportY, nViewportWidth, nViewportHeight;
	pRenderContext->GetViewport( nViewportX, nViewportY, nViewportWidth, nViewportHeight );

	// Get material and texture pointers
#ifdef NEO
	ITexture *pRtQuarterSize1 = materials->FindTexture( FULL_FRAME_TEXTURE, TEXTURE_GROUP_RENDER_TARGET );
#else
	ITexture *pRtQuarterSize1 = materials->FindTexture( "_rt_SmallFB1", TEXTURE_GROUP_RENDER_TARGET );
#endif //NEO

	{
		//=======================================================================================================//
		// At this point, pRtQuarterSize0 is filled with the fully colored glow around everything as solid glowy //
		// blobs. Now we need to stencil out the original objects by only writing pixels that have no            //
		// stencil bits set in the range we care about.                                                          //
		//=======================================================================================================//
		IMaterial *pMatHaloAddToScreen = materials->FindMaterial( "dev/halo_add_to_screen", TEXTURE_GROUP_OTHER, true );
#ifdef NEO
		IMaterial *pMatHaloTexturedAddToScreen = materials->FindMaterial( "dev/halo_textured_add_to_screen", TEXTURE_GROUP_OTHER, true );
		IMaterial *pMatHaloAddToScreenOutline = materials->FindMaterial( "dev/halo_add_to_screen_outline", TEXTURE_GROUP_OTHER, true );
#endif // NEO

		// Do not fade the glows out at all (weight = 1.0)
		IMaterialVar *pDimVar = pMatHaloAddToScreen->FindVar( "$C0_X", NULL );
		pDimVar->SetFloatValue( 1.0f );

		// Set stencil state
		ShaderStencilState_t stencilState;
		stencilState.m_bEnable = true;
		stencilState.m_nWriteMask = 0x0; // We're not changing stencil
		stencilState.m_nTestMask = 0xFF; 
		stencilState.m_nReferenceValue = 0x0;
		stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_EQUAL;
		stencilState.m_PassOp = STENCILOPERATION_KEEP;
		stencilState.m_FailOp = STENCILOPERATION_KEEP;
		stencilState.m_ZFailOp = STENCILOPERATION_KEEP;
		stencilState.SetStencilState( pRenderContext );

		// Draw quad
#ifdef NEO
		const float outlineWidth = glow_outline_effect_width.GetFloat();
		const float outlineAlpha = glow_outline_effect_alpha.GetFloat();
		if (outlineWidth && outlineAlpha)
		{
			IMaterialVar* pOutlineVar = pMatHaloAddToScreenOutline->FindVar("$C0_X", NULL);
			pOutlineVar->SetFloatValue(outlineWidth);
			IMaterialVar* pAlphaVar = pMatHaloAddToScreenOutline->FindVar("$C0_Y", NULL);
			pAlphaVar->SetFloatValue(outlineAlpha);
			pRenderContext->DrawScreenSpaceRectangle(pMatHaloAddToScreenOutline, 0, 0, nViewportWidth+1, nViewportHeight+1,
				0, 0, pRtQuarterSize1->GetActualWidth(), pRtQuarterSize1->GetActualHeight(),
				pRtQuarterSize1->GetActualWidth(),
				pRtQuarterSize1->GetActualHeight());
		}

		stencilState.m_bEnable = true;
		stencilState.m_nWriteMask = 0;
		stencilState.m_nTestMask = NEO_GLOW_OBSTRUCTED + NEO_GLOW_VIEWMODEL;
		stencilState.m_nReferenceValue = NEO_GLOW_OBSTRUCTED;
		stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_EQUAL;
		stencilState.SetStencilState( pRenderContext );

		const float alpha = glow_outline_effect_center_alpha.GetFloat();
		if (alpha)
		{
			stencilState.SetStencilState( pRenderContext );
			pDimVar->SetFloatValue(alpha);
			pRenderContext->DrawScreenSpaceRectangle(pMatHaloAddToScreen, 0, 0, nViewportWidth+1, nViewportHeight+1,
				0, 0, pRtQuarterSize1->GetActualWidth(), pRtQuarterSize1->GetActualHeight(),
				pRtQuarterSize1->GetActualWidth(),
				pRtQuarterSize1->GetActualHeight());
		}
		
		stencilState.m_bEnable = true;
		stencilState.m_nWriteMask = 0;
		stencilState.m_nTestMask = NEO_GLOW_CLOAKED + NEO_GLOW_VIEWMODEL;
		stencilState.m_nReferenceValue = NEO_GLOW_CLOAKED;
		stencilState.m_CompareFunc = STENCILCOMPARISONFUNCTION_EQUAL;
		stencilState.SetStencilState( pRenderContext );

		const float alpha2 = glow_outline_effect_textured_center_alpha.GetFloat();
		if (alpha2)
		{
			stencilState.SetStencilState( pRenderContext );
			IMaterialVar *pDimVar = pMatHaloTexturedAddToScreen->FindVar( "$C0_X", NULL );
			pDimVar->SetFloatValue(alpha2);

			int width, height;
			pRenderContext->GetWindowSize(width, height);
			IMaterialVar *pResX = pMatHaloTexturedAddToScreen->FindVar( "$C1_X", NULL );
			pResX->SetIntValue(width);
			IMaterialVar *pResY = pMatHaloTexturedAddToScreen->FindVar( "$C1_Y", NULL );
			pResY->SetIntValue(height);

			pRenderContext->DrawScreenSpaceRectangle(pMatHaloTexturedAddToScreen, 0, 0, nViewportWidth+1, nViewportHeight+1,
				0, 0, pRtQuarterSize1->GetActualWidth(), pRtQuarterSize1->GetActualHeight(),
				pRtQuarterSize1->GetActualWidth(),
				pRtQuarterSize1->GetActualHeight());
		}
#else
		pRenderContext->DrawScreenSpaceRectangle(pMatHaloAddToScreen, 0, 0, nViewportWidth, nViewportHeight,
			0.0f, -0.5f, nSrcWidth / 4 - 1, nSrcHeight / 4 - 1,
			pRtQuarterSize1->GetActualWidth(),
			pRtQuarterSize1->GetActualHeight() );

#endif // NEO
		stencilStateDisable.SetStencilState( pRenderContext );
	}
}

#ifdef NEO
// Health fill: a red rectangle that grows up from a glowing player's feet as their health
// drops. Each player's silhouette is marked into a dedicated stencil bit (NEO_GLOW_HEALTH),
// the fill rectangle is drawn stenciled on that bit, then the bit is cleared again, so that
// overlapping players don't bleed into each other. Dead players and players at full health
// are skipped.
void CGlowObjectManager::ApplyPlayerHealthFills( CMatRenderContextPtr &pRenderContext, int nSplitScreenSlot, int w, int h )
{
	// The silhouette is marked with the same material and depth-override behaviour as the
	// existing glow stencil passes; only the stencil bit differs.
	IMaterial *pMatGlowColor = materials->FindMaterial( "dev/glow_color", TEXTURE_GROUP_OTHER, true );
	IMaterial *pMatHealthFill = materials->FindMaterial( "dev/glow_health_fill", TEXTURE_GROUP_OTHER, true );

	ShaderStencilState_t stencilStateDisable;
	stencilStateDisable.m_bEnable = false;

	const float flSavedBlend = render->GetBlend();

	g_pStudioRender->ForcedMaterialOverride( pMatGlowColor );

	for ( int i = 0; i < m_GlowObjectDefinitions.Count(); ++i )
	{
		if ( m_GlowObjectDefinitions[i].IsUnused() || !m_GlowObjectDefinitions[i].ShouldDraw( nSplitScreenSlot ) )
			continue;

		// Only living players get a health fill; dead players' glows follow their ragdoll.
		C_BaseEntity *pEntity = m_GlowObjectDefinitions[i].m_hEntity.Get();
		if ( !pEntity || !pEntity->IsPlayer() || !pEntity->IsAlive() )
			continue;

		const int iMaxHealth = pEntity->GetMaxHealth();
		if ( iMaxHealth <= 0 )
			continue;

		const float flMissingHealth = 1.0f - clamp( (float)pEntity->GetHealth() / (float)iMaxHealth, 0.0f, 1.0f );
		if ( flMissingHealth <= 0.0f )
			continue; // at full health there's nothing to fill

		// Project the player's bounding box into screen space. The lowest corner on screen
		// (their feet) anchors the fill, which grows upwards from there as health drops.
		Vector mins, maxs;
		pEntity->GetRenderBoundsWorldspace( mins, maxs );

		// The fill's top is a fixed world-space height above the feet: it rises from the hull's
		// base by the missing-health fraction of the hull height. The mark pass below is clipped
		// at this height, so the fill can never paint above it regardless of the camera angle or
		// distance. The height comes from the player's collision hull rather than the model's
		// render bounds (which are static and ignore the crouch pose): the hull shrinks while
		// the player is crouched (FL_DUCKING), and the fill must track the crouched body. Hull
		// bounds are local to the player origin (which sits at the feet) and yaw doesn't affect
		// Z, so world Z = origin.z + hull z.
		C_NEO_Player *pNeoPlayer = static_cast<C_NEO_Player*>( pEntity );
		Vector hullMins, hullMaxs;
		if ( pEntity->GetFlags() & FL_DUCKING )
		{
			hullMins = VEC_DUCK_HULL_MIN_SCALED( pNeoPlayer );
			hullMaxs = VEC_DUCK_HULL_MAX_SCALED( pNeoPlayer );
		}
		else
		{
			hullMins = VEC_HULL_MIN_SCALED( pNeoPlayer );
			hullMaxs = VEC_HULL_MAX_SCALED( pNeoPlayer );
		}
		const float flFillBaseZ = pEntity->GetRenderOrigin().z + hullMins.z;
		const float flFillTopZ = flFillBaseZ + flMissingHealth * ( hullMaxs.z - hullMins.z );

		bool bAllCornersProjected = true;
		float flMinX = FLT_MAX, flMaxX = -FLT_MAX, flMinY = FLT_MAX, flMaxY = -FLT_MAX;
		for ( int c = 0; c < 8; ++c )
		{
			const Vector corner(
				( c & 1 ) ? maxs.x : mins.x,
				( c & 2 ) ? maxs.y : mins.y,
				( c & 4 ) ? maxs.z : mins.z );
			Vector screen;
			if ( ScreenTransform( corner, screen ) )
			{
				// A corner behind the camera can't be projected reliably; fall back to a
				// full-screen rectangle below instead of skipping the player.
				bAllCornersProjected = false;
				break;
			}
			const float flX = 0.5f * ( 1.0f + screen.x ) * w;
			const float flY = 0.5f * ( 1.0f - screen.y ) * h;
			flMinX = min( flMinX, flX );
			flMaxX = max( flMaxX, flX );
			flMinY = min( flMinY, flY );
			flMaxY = max( flMaxY, flY );
		}

		// The rectangle spans the hull's full projected height and is padded on the sides;
		// the stencil mask clips it to the marked silhouette, so the extra area can't paint
		// anything else. The fill's top is decided by the world-space height clip on the mark
		// pass below, not by a screen-space rectangle edge.
		int iRectX, iRectY, iRectWidth, iRectHeight;
		if ( bAllCornersProjected && flMaxY > flMinY && flMaxX > flMinX )
		{
			const float flHullScreenWidth = flMaxX - flMinX;
			const float flPadX = flHullScreenWidth;
			iRectX = (int)floor( flMinX - flPadX );
			iRectY = (int)floor( flMinY );
			iRectWidth = (int)ceil( flHullScreenWidth + 2.0f * flPadX );
			iRectHeight = (int)ceil( flMaxY - flMinY );
		}
		else
		{
			// Some hull corners are behind the camera (the player is very close, or the camera
			// is inside the hull), so their projections are garbage. The mark pass still
			// frustum-clips the model correctly, so cover the whole screen instead - the stencil
			// restricts the fill to the marked silhouette, and a player wholly behind the camera
			// marks nothing, which leaves the rectangle a no-op.
			iRectX = 0;
			iRectY = 0;
			iRectWidth = w + 1;
			iRectHeight = h + 1;
		}

		// The mark passes are studio draws, and studio draws take their alpha from SetBlend (that's
		// how the glow colours work), so they must run at blend 0 to stay invisible. The previous
		// player's fill pass left the blend at 1.0, so reset it here every iteration.
		render->SetBlend( 0.0f );

		// SetHeightClipZ shares its slot with fog Z ("fog z is always used for heightclipz for
		// now" - imaterialsystem.h), so save the fog Z and clip mode and restore them afterwards
		// to avoid leaking the clip plane into the rest of the frame.
		float flSavedFogStart, flSavedFogEnd, flSavedFogZ;
		pRenderContext->GetFogDistances( &flSavedFogStart, &flSavedFogEnd, &flSavedFogZ );
		MaterialHeightClipMode_t savedClipMode = pRenderContext->GetHeightClipMode();
		pRenderContext->SetFogZ( flFillTopZ );
		pRenderContext->SetHeightClipZ( flFillTopZ );

		// Depth testing is on for both mark passes (the engine's default LEQUAL comparison).
		pRenderContext->OverrideDepthEnable( true, true );

		// Pass 1: draw the portion of the model the clip removes (everything above flFillTopZ)
		// into the depth buffer only - no colour, no stencil. Looking down at the player,
		// perspective makes the lower portion's far-side triangles project *higher* on screen
		// than the near-side ones at the same world height, landing above the fill line. The
		// cut-off upper portion occupies those same screen pixels and is closer to the camera,
		// so writing its depth first lets pass 2's depth test reject those errant far-side
		// triangles instead of stencilling them.
		stencilStateDisable.SetStencilState( pRenderContext );
		pRenderContext->SetHeightClipMode( MATERIAL_HEIGHTCLIPMODE_RENDER_ABOVE_HEIGHT );
		pRenderContext->OverrideColorWriteEnable( true, false );
		m_GlowObjectDefinitions[i].DrawModel( false );
		pRenderContext->OverrideColorWriteEnable( false, false );

		// Pass 2: draw the lower portion (below flFillTopZ), depth-tested against pass 1 (and the
		// scene), marking the health stencil bit. Fragments that fail the depth test - the
		// far-side triangles the upper portion occludes - hit ZFailOp, which must be KEEP so they
		// are NOT marked. Body only: the health fill shouldn't cover weapons/attachments.
		ShaderStencilState_t markState;
		markState.m_bEnable = true;
		markState.m_nReferenceValue = NEO_GLOW_HEALTH;
		markState.m_nTestMask = 0xFF;
		markState.m_CompareFunc = STENCILCOMPARISONFUNCTION_ALWAYS;
		markState.m_PassOp = STENCILOPERATION_REPLACE;
		markState.m_FailOp = STENCILOPERATION_KEEP;
		markState.m_ZFailOp = STENCILOPERATION_KEEP;
		markState.m_nWriteMask = NEO_GLOW_HEALTH;
		markState.SetStencilState( pRenderContext );

		pRenderContext->SetHeightClipMode( MATERIAL_HEIGHTCLIPMODE_RENDER_BELOW_HEIGHT );

		// Depth bias toward the camera for the marking pass: remap this pass's projected depth
		// into [0, 1-bias] so every fragment lands a hair closer than the same pixel's unbiased
		// depth (the viewmodel uses the same DepthRange trick to keep itself from poking into
		// walls). At the fill line the upper and lower portions are nearly coplanar, so the
		// depth comparison there would otherwise flip per-pixel and the fill line z-fights.
		// The bias lets the lower portion win those ties, while genuine occlusion (far-side
		// triangles the upper portion really covers) differs by far more than the bias and is
		// still rejected. The shifted depth writes are harmless: the fill and clear passes draw
		// with depth testing off, and nothing else depth-tests against this region this frame.
		const float kFlHealthMarkDepthBias = 1.0e-4f;
		pRenderContext->DepthRange( 0.0f, 1.0f - kFlHealthMarkDepthBias );
		m_GlowObjectDefinitions[i].DrawModel( false );
		pRenderContext->DepthRange( 0.0f, 1.0f );

		pRenderContext->SetHeightClipMode( savedClipMode );
		pRenderContext->SetFogZ( flSavedFogZ );

		// Draw the fill rectangle, stenciled to the marked silhouette. The fill material is
		// $translucent, so its opacity comes from the texture's alpha channel; SetBlend is only
		// reset to 1.0 here to undo the mark pass's blend of 0 (it has no effect on the fill's
		// alpha for a material-system draw).
		pRenderContext->OverrideDepthEnable( false, false );
		render->SetBlend( 1.0f );

		ShaderStencilState_t fillState;
		fillState.m_bEnable = true;
		fillState.m_nWriteMask = 0;
		fillState.m_nTestMask = NEO_GLOW_HEALTH;
		fillState.m_nReferenceValue = NEO_GLOW_HEALTH;
		fillState.m_CompareFunc = STENCILCOMPARISONFUNCTION_EQUAL;
		fillState.m_PassOp = STENCILOPERATION_KEEP;
		fillState.m_FailOp = STENCILOPERATION_KEEP;
		fillState.m_ZFailOp = STENCILOPERATION_KEEP;
		fillState.SetStencilState( pRenderContext );

		pRenderContext->DrawScreenSpaceRectangle( pMatHealthFill, iRectX, iRectY, iRectWidth, iRectHeight,
			0.0f, 0.0f, 1.0f, 1.0f, 1, 1 );

		// Clear the health bit again (without touching the other bits) so that the next
		// player can't inherit this player's marked pixels. This is a full-screen material
		// draw and SetBlend does not suppress its colour, so colour writes are disabled
		// explicitly here - only the stencil write should take effect.
		pRenderContext->OverrideColorWriteEnable( true, false );

		ShaderStencilState_t clearState;
		clearState.m_bEnable = true;
		clearState.m_nWriteMask = NEO_GLOW_HEALTH;
		clearState.m_nTestMask = 0xFF;
		clearState.m_nReferenceValue = 0;
		clearState.m_CompareFunc = STENCILCOMPARISONFUNCTION_ALWAYS;
		clearState.m_PassOp = STENCILOPERATION_REPLACE;
		clearState.m_FailOp = STENCILOPERATION_REPLACE;
		clearState.m_ZFailOp = STENCILOPERATION_REPLACE;
		clearState.SetStencilState( pRenderContext );

		pRenderContext->DrawScreenSpaceRectangle( pMatHealthFill, 0, 0, w + 1, h + 1,
			0.0f, 0.0f, 1.0f, 1.0f, 1, 1 );

		pRenderContext->OverrideColorWriteEnable( false, false );
	}

	render->SetBlend( flSavedBlend );
	g_pStudioRender->ForcedMaterialOverride( NULL );
	pRenderContext->OverrideDepthEnable( false, false );
	stencilStateDisable.SetStencilState( pRenderContext );
}
#endif // NEO

#ifdef NEO
Vector4D CGlowObjectManager::GlowObjectDefinition_t::GetGlowDrawColor() const
{
	// Dead players' glows switch to a blend of their team colour and grey once the death
	// transition has passed its invisible point, to match their IFF markers.
	if (C_BaseEntity* pEntity = m_hEntity.Get();
		pEntity->IsPlayer() && !pEntity->IsAlive())
	{
		Vector4D color;
		GetDeadPlayerColor(static_cast<C_NEO_Player *>(pEntity), color);
		return color;
	}
	return m_vGlowColor;
}

#endif // NEO
void CGlowObjectManager::GlowObjectDefinition_t::DrawModel( bool bIncludeAttachments )
{
#ifdef NEO
	if (C_BaseEntity *pEntity = GetGlowDrawEntity())
	{
		pEntity->DrawModel( STUDIO_RENDER | STUDIO_IGNORE_NEO_EFFECTS );
		C_BaseEntity *pAttachment = pEntity->FirstMoveChild();
#else
	if ( m_hEntity.Get() )
	{
		m_hEntity->DrawModel( STUDIO_RENDER );
		C_BaseEntity *pAttachment = m_hEntity->FirstMoveChild();
#endif // NEO

		if ( bIncludeAttachments )
		{
			while ( pAttachment != NULL )
			{
				if ( !g_GlowObjectManager.HasGlowEffect( pAttachment ) && pAttachment->ShouldDraw() )
				{
#ifdef NEO
					pAttachment->DrawModel( STUDIO_RENDER | STUDIO_IGNORE_NEO_EFFECTS );
#else
					pAttachment->DrawModel( STUDIO_RENDER );
#endif // NEO
				}
				pAttachment = pAttachment->NextMovePeer();
			}
		}
	}
}

#ifdef NEO
// NEO TODO (Adam) sort m_GlowObjectDefinitions so objects further away get drawn first. m_GlowObjectDefinitions maintains a linked list and a nextFreeIndex, and so does each element
// and glowing objects hold a reference to m_GlowObjectDefinitions via CGlowObject so sorting it would require updating all of these, or maybe a second list could be maintained instead?
// alternatively we could do away with the linked list and make C_BaseEntity hold the reference instead of C_BaseCombatCharacter and C_TeamTrainWatcher.
// This would also allow us to make any entity glow instead of just these two classes (or any attachment of these two classes)

//void CGlowObjectManager::SortGlowEffects()
//{
//	C_NEO_Player* pLocalPlayer = C_NEO_Player::GetLocalNEOPlayer();
//	if (!pLocalPlayer)
//	{
//		return;
//	}
//	static Vector localPlayerEyePosition = pLocalPlayer->EyePosition();
//
//	m_GlowObjectDefinitions.InPlaceQuickSort([](const GlowObjectDefinition_t* first, const GlowObjectDefinition_t* second)->int{ 
//		C_BaseEntity* firstEntity = first->m_hEntity.Get();
//		C_BaseEntity* secondEntity = second->m_hEntity.Get();
//		if (!firstEntity || !secondEntity)
//		{
//			return 0;
//		}
//
//		return secondEntity->GetAbsOrigin().DistToSqr(localPlayerEyePosition) - firstEntity->GetAbsOrigin().DistToSqr(localPlayerEyePosition);
//	});
//}

#endif // NEO
#endif // GLOWS_ENABLE
