// Neo: world-space normal reconstruction from hardware depth (INTZ).
//
// Reconstructs view-space positions from the depth texture around each pixel,
// computes the surface normal from finite-difference tangents (5-tap, edge-
// aware), then rotates it into Source world space with the camera basis.
//
// The overlay (NeoHWDepth_DrawOverlay) feeds near/far, the FOV tangents and the
// camera basis per-frame as material params; the SHADER_PARAM defaults below are
// only a fallback for draws that don't feed them. Depth is exposed as the
// standard $basetexture param (SSAO convention) and fed by the overlay.
//
// Depth convention: INTZ exposes normalized [0,1] D3D9 depth in .r.
//   viewZ = near*far / (far - depth*(far-near))
#include "BaseVSShader.h"

#include "neo_passthrough_vs30.inc"
#include "neo_worldnormal_ps30.inc"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

BEGIN_SHADER(Neo_WorldNormal, "World-space normals reconstructed from hardware depth.")

BEGIN_SHADER_PARAMS
	SHADER_PARAM(BASETEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_FullFrameDepthHW", "Hardware depth render target to reconstruct")
	SHADER_PARAM(ZNEAR, SHADER_PARAM_TYPE_FLOAT, "3", "Camera near plane; fed from CViewSetup::zNear by the overlay")
	SHADER_PARAM(ZFAR, SHADER_PARAM_TYPE_FLOAT, "16384", "Camera far plane; fed from CViewSetup::zFar by the overlay")
	SHADER_PARAM(TANX, SHADER_PARAM_TYPE_FLOAT, "1", "tan(horizontal FOV / 2); fed by the overlay")
	SHADER_PARAM(TANY, SHADER_PARAM_TYPE_FLOAT, "1", "tan(vertical FOV / 2); fed by the overlay")
	SHADER_PARAM(VIEWRIGHT, SHADER_PARAM_TYPE_VEC3, "[1 0 0]", "Camera right axis in world space; fed by the overlay")
	SHADER_PARAM(VIEWUP, SHADER_PARAM_TYPE_VEC3, "[0 1 0]", "Camera up axis in world space; fed by the overlay")
	SHADER_PARAM(VIEWFORWARD, SHADER_PARAM_TYPE_VEC3, "[0 0 1]", "Camera forward axis in world space; fed by the overlay")
	SHADER_PARAM(NORMALMETHOD, SHADER_PARAM_TYPE_FLOAT, "0", "Reconstruction method: 0 = 5-tap edge-aware, 1 = Yuwen 9-tap second-order; fed from r_neo_hwdepth_normalmethod by the overlay")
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

		DECLARE_STATIC_PIXEL_SHADER(neo_worldnormal_ps30);
		SET_STATIC_PIXEL_SHADER(neo_worldnormal_ps30);
	}

	DYNAMIC_STATE
	{
		BindTexture(SHADER_SAMPLER0, BASETEXTURE);

		// Texel size from the bound depth texture (for the neighbor taps).
		ITexture *pDepthTex = params[BASETEXTURE]->GetTextureValue();
		float g_TexelSize[2];
		if (pDepthTex != NULL && !pDepthTex->IsError())
		{
			g_TexelSize[0] = 1.0f / (float)pDepthTex->GetActualWidth();
			g_TexelSize[1] = 1.0f / (float)pDepthTex->GetActualHeight();
		}
		else
		{
			g_TexelSize[0] = 0.0f;
			g_TexelSize[1] = 0.0f;
		}
		pShaderAPI->SetPixelShaderConstant(0, g_TexelSize);

		float g_Proj[4];
		g_Proj[0] = params[ZNEAR]->GetFloatValue();
		g_Proj[1] = params[ZFAR]->GetFloatValue();
		g_Proj[2] = params[TANX]->GetFloatValue();
		g_Proj[3] = params[TANY]->GetFloatValue();
		pShaderAPI->SetPixelShaderConstant(1, g_Proj);

		float g_Right[4];
		float g_Up[4];
		float g_Forward[4];
		params[VIEWRIGHT]->GetVecValue(g_Right, 3);
		params[VIEWUP]->GetVecValue(g_Up, 3);
		params[VIEWFORWARD]->GetVecValue(g_Forward, 3);
		g_Right[3] = 0.0f;
		g_Up[3] = 0.0f;
		g_Forward[3] = 0.0f;
		pShaderAPI->SetPixelShaderConstant(2, g_Right);
		pShaderAPI->SetPixelShaderConstant(3, g_Up);
		pShaderAPI->SetPixelShaderConstant(4, g_Forward);

		// Reconstruction method (5-tap vs Yuwen 9-tap) in c5.x.
		float g_Recon[4];
		g_Recon[0] = params[NORMALMETHOD]->GetFloatValue();
		g_Recon[1] = 0.0f;
		g_Recon[2] = 0.0f;
		g_Recon[3] = 0.0f;
		pShaderAPI->SetPixelShaderConstant(5, g_Recon);

		DECLARE_DYNAMIC_VERTEX_SHADER(neo_passthrough_vs30);
		SET_DYNAMIC_VERTEX_SHADER(neo_passthrough_vs30);

		DECLARE_DYNAMIC_PIXEL_SHADER(neo_worldnormal_ps30);
		SET_DYNAMIC_PIXEL_SHADER(neo_worldnormal_ps30);
	}

	Draw();
}
END_SHADER