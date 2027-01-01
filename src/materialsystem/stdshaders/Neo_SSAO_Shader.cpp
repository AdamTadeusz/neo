#include "BaseVSShader.h"

#include "neo_passthrough_vs30.inc"
#include "neo_ssao_ps30.inc"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// Neo hemisphere SSAO tuning. NOTE: radius/bias are now WORLD-SPACE units (the
// old tutorial SSAO used opaque depth-encoding units); near/far/tanX/tanY are
// not cvars - they are fed per-frame from the main view as material params (see
// DoSSAO), because the SSAO linearizes/reprojects the hardware INTZ depth.
ConVar mat_neo_ssao_samples("mat_neo_ssao_samples", "16", FCVAR_CHEAT, "Hemisphere kernel sample count.", true, 4.0f, true, 64.0f);
ConVar mat_neo_ssao_radius("mat_neo_ssao_radius", "64", FCVAR_CHEAT, "World-space sampling radius (units).", true, 1.0f, true, 512.0f);
ConVar mat_neo_ssao_bias("mat_neo_ssao_bias", "2", FCVAR_CHEAT, "World-space self-occlusion bias (units).", true, 0.0f, true, 64.0f);
ConVar mat_neo_ssao_intensity("mat_neo_ssao_intensity", "1.5", FCVAR_CHEAT, "AO strength multiplier.", true, 0.0f, true, 8.0f);
ConVar mat_neo_ssao_power("mat_neo_ssao_power", "1", FCVAR_CHEAT, "AO curve power (>1 = darker/stronger).", true, 0.1f, true, 4.0f);

BEGIN_SHADER(Neo_SSAO, "Help for my shader.")

BEGIN_SHADER_PARAMS
	SHADER_PARAM(BASETEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_FullFrameFB", "Full frame buffer (color / luminance source)")
	SHADER_PARAM(DEPTHTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_FullFrameDepthHW", "Hardware depth (INTZ, raw [0,1] D3D9 in .r) sampled for occlusion")
	SHADER_PARAM(ZNEAR, SHADER_PARAM_TYPE_FLOAT, "1", "Camera near plane for depth linearization; fed from the main view by DoSSAO")
	SHADER_PARAM(ZFAR, SHADER_PARAM_TYPE_FLOAT, "16384", "Camera far plane for depth linearization; fed from the main view by DoSSAO")
	SHADER_PARAM(TANX, SHADER_PARAM_TYPE_FLOAT, "1", "tan(horizontal FOV / 2); fed from the main view by DoSSAO for view-space reconstruction/reprojection")
	SHADER_PARAM(TANY, SHADER_PARAM_TYPE_FLOAT, "1", "tan(vertical FOV / 2); fed from the main view by DoSSAO")
END_SHADER_PARAMS

SHADER_INIT
{
	if (params[BASETEXTURE]->IsDefined())
	{
		LoadTexture(BASETEXTURE);
	}
}

bool NeedsFullFrameBufferTexture(IMaterialVar **params, bool bCheckSpecificToThisFrame /* = true */) const
{
	return true;
}

SHADER_FALLBACK
{
	// Requires DX9 + above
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
		pShaderShadow->EnableTexture(SHADER_SAMPLER1, true);

		DECLARE_STATIC_VERTEX_SHADER(neo_passthrough_vs30);
		SET_STATIC_VERTEX_SHADER(neo_passthrough_vs30);

		DECLARE_STATIC_PIXEL_SHADER(neo_ssao_ps30);
		SET_STATIC_PIXEL_SHADER(neo_ssao_ps30);
	}

	DYNAMIC_STATE
	{
		BindTexture(SHADER_SAMPLER0, BASETEXTURE);
		// s1 = hardware depth (INTZ). Fed by DoSSAO from NeoHWDepth_GetTexture();
		// the shader linearizes it with $znear/$zfar for occlusion testing.
		BindTexture(SHADER_SAMPLER1, DEPTHTEXTURE);

		ITexture *src_texture = params[BASETEXTURE]->GetTextureValue();

		const int width = src_texture->GetActualWidth();
		const int height = src_texture->GetActualHeight();

		const float g_TexelSize[2] = { 1.0f / float(width), 1.0f / float(height) };
		const float samples = mat_neo_ssao_samples.GetFloat();
		const float radius = mat_neo_ssao_radius.GetFloat();
		const float bias = mat_neo_ssao_bias.GetFloat();
		const float intensity = mat_neo_ssao_intensity.GetFloat();
		const float power = mat_neo_ssao_power.GetFloat();
		// View geometry comes from the main view (material params), not cvars:
		// the SSAO must linearize/reproject the INTZ depth with the planes/FOV
		// that produced it.
		const float znear = params[ZNEAR]->GetFloatValue();
		const float zfar = params[ZFAR]->GetFloatValue();
		const float tanx = params[TANX]->GetFloatValue();
		const float tany = params[TANY]->GetFloatValue();
		const float g_TanXY[2] = { tanx, tany };

		pShaderAPI->SetPixelShaderConstant(0, g_TexelSize);
		pShaderAPI->SetPixelShaderConstant(1, &samples);
		pShaderAPI->SetPixelShaderConstant(2, &radius);
		pShaderAPI->SetPixelShaderConstant(3, &bias);
		pShaderAPI->SetPixelShaderConstant(4, &intensity);
		pShaderAPI->SetPixelShaderConstant(5, &power);
		pShaderAPI->SetPixelShaderConstant(6, &znear);
		pShaderAPI->SetPixelShaderConstant(7, &zfar);
		pShaderAPI->SetPixelShaderConstant(8, g_TanXY);

		DECLARE_DYNAMIC_VERTEX_SHADER(neo_passthrough_vs30);
		SET_DYNAMIC_VERTEX_SHADER(neo_passthrough_vs30);

		DECLARE_DYNAMIC_PIXEL_SHADER(neo_ssao_ps30);
		SET_DYNAMIC_PIXEL_SHADER(neo_ssao_ps30);
	}

	Draw();
}
END_SHADER
