// Neo: linearized-depth debug view shader.
//
// Samples the hardware depth render target (_rt_FullFrameDepthHW, INTZ) and
// converts the nonlinear window-space depth into view-space distance, both
// for display and as the foundation for the comic/SSAO effects. Drawn
// through the r_depthoverlay / r_neo_hwdepth_overlaymat overlay path; see
// NeoHWDepth_DrawOverlay in viewrender.cpp.
//
// The depth texture is exposed as the standard $basetexture param (SSAO
// convention). The overlay feed path resolves the render target by name and
// sets the pointer explicitly (the proven ___debug mechanism), so the RT is
// bound correctly regardless of shader-side name resolution.
//
// Near/far are fed per-draw from the main CViewSetup's zNear/zFar - the planes
// that built the projection matrix producing this frame's depth - via the
// $znear/$zfar material params (set by NeoHWDepth_DrawOverlay). The SHADER_PARAM
// defaults below are only a fallback for draws that don't feed them.
#include "BaseVSShader.h"

#include "neo_passthrough_vs30.inc"
#include "neo_lineardepth_ps30.inc"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// near/far are no longer cvars: they are fed per-draw from the view projection
// via the $znear/$zfar material params (see BEGIN_SHADER_PARAMS below).
ConVar mat_neo_lineardepth_range( "mat_neo_lineardepth_range", "2048", FCVAR_CHEAT,
	"Display range in world units: this distance maps to white.", true, 1.0f, true, 1000000.0f );
ConVar mat_neo_lineardepth_gamma( "mat_neo_lineardepth_gamma", "0.45", FCVAR_CHEAT,
	"Gamma applied to the normalized distance (lower = brighter near field).", true, 0.01f, true, 10.0f );
ConVar mat_neo_lineardepth_channel( "mat_neo_lineardepth_channel", "0", FCVAR_CHEAT,
	"Which channel of the depth texture holds depth: 0 = .r (showz convention), 1 = .a.", true, 0.0f, false, 1.0f );

BEGIN_SHADER(Neo_LinearDepth, "Linearized hardware depth debug view.")

BEGIN_SHADER_PARAMS
	SHADER_PARAM(BASETEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_FullFrameDepthHW", "Hardware depth render target to linearize")
	SHADER_PARAM(ZNEAR, SHADER_PARAM_TYPE_FLOAT, "0.5", "Camera near plane; fed from CViewSetup::zNear by the overlay")
	SHADER_PARAM(ZFAR, SHADER_PARAM_TYPE_FLOAT, "16384", "Camera far plane; fed from CViewSetup::zFar by the overlay")
END_SHADER_PARAMS

SHADER_INIT
{
	if (params[BASETEXTURE]->IsDefined())
	{
		LoadTexture(BASETEXTURE);
	}
}

SHADER_FALLBACK
{
	// Requires DX9 + above (INTZ sampling).
	if (g_pHardwareConfig->GetDXSupportLevel() < 90)
	{
		Assert(0);
		return "Wireframe";
	}
	return 0;
}

SHADER_DRAW
{
	SHADOW_STATE
	{
		const int fmt = VERTEX_POSITION;
		pShaderShadow->VertexShaderVertexFormat(fmt, 1, 0, 0);

		pShaderShadow->EnableDepthWrites(false);

		pShaderShadow->EnableTexture(SHADER_SAMPLER0, true);

		DECLARE_STATIC_VERTEX_SHADER(neo_passthrough_vs30);
		SET_STATIC_VERTEX_SHADER(neo_passthrough_vs30);

		DECLARE_STATIC_PIXEL_SHADER(neo_lineardepth_ps30);
		SET_STATIC_PIXEL_SHADER(neo_lineardepth_ps30);
	}

	DYNAMIC_STATE
	{
		BindTexture(SHADER_SAMPLER0, BASETEXTURE);

		float g_Params[4];
		g_Params[0] = params[ZNEAR]->GetFloatValue();
		g_Params[1] = params[ZFAR]->GetFloatValue();
		g_Params[2] = mat_neo_lineardepth_range.GetFloat();
		g_Params[3] = mat_neo_lineardepth_gamma.GetFloat();
		pShaderAPI->SetPixelShaderConstant(0, g_Params);

		float g_Select[4];
		g_Select[0] = mat_neo_lineardepth_channel.GetFloat();
		g_Select[1] = 0.0f;
		g_Select[2] = 0.0f;
		g_Select[3] = 0.0f;
		pShaderAPI->SetPixelShaderConstant(1, g_Select);

		DECLARE_DYNAMIC_VERTEX_SHADER(neo_passthrough_vs30);
		SET_DYNAMIC_VERTEX_SHADER(neo_passthrough_vs30);

		DECLARE_DYNAMIC_PIXEL_SHADER(neo_lineardepth_ps30);
		SET_DYNAMIC_PIXEL_SHADER(neo_lineardepth_ps30);
	}

	Draw();
}
END_SHADER