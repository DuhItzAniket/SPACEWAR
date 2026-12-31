# Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
"""
UE 5.9 Python Editor Asset & Map Generator for SPACEWAR (Dorvi-293).

Creates and compiles real UE 5.9 DX12/SM6 procedural Material assets in
/Game/Spacewar/Materials/ backed by the project's /Project/SPACEWAR/Private/*.usf
HLSL libraries (with automatic clean procedural fallbacks if shader compilation
reports errors), authors the dark deep-space playable star-system map
/Game/Spacewar/Maps/L_Dorvi293, saves all packages under /Game/Spacewar, and
provides GPU-rendered screenshot / high-res capture helpers for live RTX 4050
frame verification.

Usage (UE 5.9 Editor commandlet / batch):
    UnrealEditor-Cmd.exe SPACEWAR.uproject \
        -ExecutePythonScript=Tools/ue59_generate_assets.py \
        -AllowCommandletRendering -unattended -nopause -d3d12 -PreferNvidia

Optional script arguments (passed after the script path in quotes if supported,
or via SPACEWAR_* environment variables):
    --capture-dir <path>      Capture rendered RTX 4050 PNG frames of Dorvi-293
    --capture-only            Skip material/map authoring and only capture frames
    --res <WxH>               Capture resolution (default: 1920x1080)
    --skip-materials          Skip material generation
    --skip-map                Skip map generation
    SPACEWAR_CAPTURE_DIR      Env-var alternative to --capture-dir
    SPACEWAR_CAPTURE_RES      Env-var alternative to --res (e.g. 1920x1080)
    SPACEWAR_CAPTURE_ONLY     Set to 1 to skip generation and only capture
"""

import argparse
import math
import os
import sys

import unreal

MATERIALS_DIR = "/Game/Spacewar/Materials"
MAPS_DIR = "/Game/Spacewar/Maps"
DORVI293_MAP_PATH = f"{MAPS_DIR}/L_Dorvi293"

SHADER_STARFIELD = "/Project/SPACEWAR/Private/ProceduralStarfield.usf"
SHADER_PLANET = "/Project/SPACEWAR/Private/ProceduralPlanetSurface.usf"
SHADER_ATMOSPHERE = "/Project/SPACEWAR/Private/AtmosphericScattering.usf"
SHADER_BLACKHOLE = "/Project/SPACEWAR/Private/BlackHoleLensing.usf"
SHADER_NEBULA = "/Project/SPACEWAR/Private/VolumetricNebula.usf"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


# ---------------------------------------------------------------------------
# Logging & Subsystem Helpers
# ---------------------------------------------------------------------------

def _log(msg: str) -> None:
    unreal.log(f"[SPACEWAR Assets] {msg}")


def _warn(msg: str) -> None:
    unreal.log_warning(f"[SPACEWAR Assets] {msg}")


def _err(msg: str) -> None:
    unreal.log_error(f"[SPACEWAR Assets] {msg}")


def _get_level_editor_subsystem():
    try:
        return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    except Exception:
        return None


def _get_editor_actor_subsystem():
    try:
        return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    except Exception:
        return None


def _get_unreal_editor_subsystem():
    try:
        return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    except Exception:
        return None


def _get_editor_world():
    ue_sub = _get_unreal_editor_subsystem()
    if ue_sub is not None:
        world = ue_sub.get_editor_world()
        if world is not None:
            return world
    try:
        return unreal.EditorLevelLibrary.get_editor_world()
    except Exception:
        return None


def _spawn_actor(actor_class, location, rotation=None, transient=False):
    rot = rotation if rotation is not None else unreal.Rotator(0.0, 0.0, 0.0)
    actor_sub = _get_editor_actor_subsystem()
    if actor_sub is not None:
        return actor_sub.spawn_actor_from_class(actor_class, location, rot, transient)
    return unreal.EditorLevelLibrary.spawn_actor_from_class(actor_class, location, rot, transient)


def _destroy_actor(actor) -> None:
    if actor is None:
        return
    actor_sub = _get_editor_actor_subsystem()
    if actor_sub is not None:
        actor_sub.destroy_actor(actor)
    else:
        unreal.EditorLevelLibrary.destroy_actor(actor)


def _get_all_level_actors():
    actor_sub = _get_editor_actor_subsystem()
    if actor_sub is not None:
        return list(actor_sub.get_all_level_actors())
    return list(unreal.EditorLevelLibrary.get_all_level_actors())


# ---------------------------------------------------------------------------
# Material Graph Builder Helpers
# ---------------------------------------------------------------------------

def _get_or_create_material(asset_name: str, package_path: str = MATERIALS_DIR):
    if not EAL.does_directory_exist(package_path):
        EAL.make_directory(package_path)

    full_path = f"{package_path}/{asset_name}"
    if EAL.does_asset_exist(full_path):
        mat = EAL.load_asset(full_path)
        if isinstance(mat, unreal.Material):
            MEL.delete_all_material_expressions(mat)
            return mat
        _warn(f"Existing asset at {full_path} is not a Material; deleting and recreating.")
        EAL.delete_asset(full_path)

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    factory = unreal.MaterialFactoryNew()
    mat = asset_tools.create_asset(asset_name, package_path, unreal.Material, factory)
    if mat is None:
        raise RuntimeError(f"Failed to create Material asset at {full_path}")
    return mat


def _make_scalar_param(mat, name: str, default_value: float, x: int, y: int, group: str = "Spacewar"):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", float(default_value))
    node.set_editor_property("group", group)
    return node


def _make_vector_param(mat, name: str, rgba, x: int, y: int, group: str = "Spacewar"):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property(
        "default_value",
        unreal.LinearColor(float(rgba[0]), float(rgba[1]), float(rgba[2]), float(rgba[3])),
    )
    node.set_editor_property("group", group)
    return node


def _make_constant(mat, value: float, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", float(value))
    return node


def _make_world_to_local_vector(mat, src_expr, x: int, y: int):
    xform = MEL.create_material_expression(mat, unreal.MaterialExpressionTransform, x, y)
    xform.set_editor_property(
        "transform_source_type",
        unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
    )
    xform.set_editor_property(
        "transform_type",
        unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL,
    )
    _connect_expr(src_expr, "", xform, "")
    return xform


def _make_world_to_local_normal(mat, x: int, y: int):
    wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, x - 260, y)
    xform = _make_world_to_local_vector(mat, wn, x, y)
    return wn, xform


def _make_custom_node(
    mat,
    description: str,
    code: str,
    output_type,
    input_specs,
    include_paths=None,
    additional_outputs=None,
    x: int = -160,
    y: int = 0,
):
    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    custom.set_editor_property("description", description)
    custom.set_editor_property("output_type", output_type)
    custom.set_editor_property("code", code)

    if include_paths:
        custom.set_editor_property("include_file_paths", list(include_paths))

    custom_inputs = []
    for input_name, _src_node, _src_pin in input_specs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        custom_inputs.append(ci)
    custom.set_editor_property("inputs", custom_inputs)

    if additional_outputs:
        custom_outputs = []
        for out_name, out_type in additional_outputs:
            co = unreal.CustomOutput()
            co.set_editor_property("output_name", out_name)
            co.set_editor_property("output_type", out_type)
            custom_outputs.append(co)
        custom.set_editor_property("additional_outputs", custom_outputs)

    for input_name, src_node, src_pin in input_specs:
        _connect_expr(src_node, src_pin, custom, input_name)

    return custom


def _connect_expr(from_expr, from_output: str, to_expr, to_input: str) -> None:
    if not MEL.connect_material_expressions(from_expr, from_output, to_expr, to_input):
        raise RuntimeError(
            f"Failed to connect {from_expr.get_name()}.{from_output!r} -> {to_expr.get_name()}.{to_input!r}"
        )


def _connect_prop(from_expr, from_output: str, mat_prop) -> None:
    if not MEL.connect_material_property(from_expr, from_output, mat_prop):
        raise RuntimeError(
            f"Failed to connect {from_expr.get_name()}.{from_output!r} -> {mat_prop}"
        )


def _recompile_material_safe(mat):
    """
    Recompiles the material in UE 5.9 and returns (compiled_with_renderer, errors_list).
    When invoked from a commandlet without -AllowCommandletRendering, UE 5.9 updates
    the graph and then raises a script error because no renderer is active; we catch
    that specific condition cleanly while still propagating real shader errors.
    """
    MEL.layout_material_expressions(mat)
    try:
        errors = list(MEL.recompile_material(mat))
        return True, [str(e) for e in errors]
    except Exception as exc:
        msg = str(exc)
        if "no renderer" in msg.lower() or "allowcommandletrendering" in msg.lower():
            _warn(
                f"{mat.get_name()}: graph saved without shader map compile (pass -AllowCommandletRendering "
                f"to compile DX12 SM6 shaders synchronously during commandlet runs)."
            )
            return False, []
        return True, [msg]


def _finalize_material_with_fallback(mat, fallback_builder) -> str:
    """Compiles mat; if DX12 SM6 shader compilation reports any errors, rebuilds with fallback_builder."""
    has_renderer, errors = _recompile_material_safe(mat)
    if not errors:
        mode = "custom-hlsl-verified" if has_renderer else "custom-hlsl-graph-only"
        _log(f"Compiled {mat.get_path_name()} cleanly ({mode}).")
        return mode

    _warn(f"{mat.get_name()} custom HLSL compile reported {len(errors)} error(s): {errors[:3]}")
    _warn(f"Rebuilding {mat.get_name()} with clean parameterized procedural UE expression fallback.")
    MEL.delete_all_material_expressions(mat)
    fallback_builder(mat)
    has_renderer_fb, fb_errors = _recompile_material_safe(mat)
    if fb_errors:
        raise RuntimeError(f"Fallback material {mat.get_name()} failed to compile: {fb_errors}")
    mode = "procedural-fallback-verified" if has_renderer_fb else "procedural-fallback-graph-only"
    _log(f"Compiled {mat.get_path_name()} cleanly ({mode}).")
    return mode


# ---------------------------------------------------------------------------
# Material Definitions (6 Canonical SPACEWAR Materials)
# ---------------------------------------------------------------------------

def build_m_spacewar_star():
    mat = _get_or_create_material("M_SpacewarStar")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", False)

    wn, local_n = _make_world_to_local_normal(mat, -560, -260)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -560, -140)
    time_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -560, -40)

    p_color = _make_vector_param(mat, "Color", (1.0, 0.90, 0.72, 1.0), -560, 60)
    p_temp = _make_scalar_param(mat, "TemperatureK", 5778.0, -560, 220)
    p_use_temp = _make_scalar_param(mat, "UseTemperature", 0.0, -560, 310)
    p_intensity = _make_scalar_param(mat, "EmissiveIntensity", 4.5, -560, 400)
    p_scale = _make_scalar_param(mat, "GranulationScale", 5.5, -560, 490)

    hlsl_code = """
float3 nLocal = normalize(LocalNormal + float3(1e-5, 0.0, 0.0));
float3 nWorld = normalize(WorldNormal + float3(1e-5, 0.0, 0.0));
float3 vDir = normalize(ViewDir + float3(1e-5, 0.0, 0.0));

float3 kelvinCol = SW_KelvinToLinearRGB(TemperatureK);
float3 baseCol = lerp(Color, kelvinCol, saturate(UseTemperature));

float3 drift = float3(TimeSec * 0.08, -TimeSec * 0.05, TimeSec * 0.04);
float granScale = max(GranulationScale, 0.5);
float cells = SW_FBM3D(nLocal * granScale + drift, 4);
float fine = SW_FBM3D(nLocal * granScale * 2.4 - drift * 1.5, 3);
float plasma = saturate(cells * 0.72 + fine * 0.45);

float ndotv = saturate(dot(nWorld, vDir));
float limbDarkening = lerp(0.58, 1.25, pow(max(ndotv, 1e-4), 0.45));
float coronaRim = pow(max(1.0 - ndotv, 1e-4), 3.6) * 0.85;
float sunspots = smoothstep(0.24, 0.62, plasma);

float3 coreColor = lerp(baseCol * 0.55, baseCol * 1.45 + float3(0.25, 0.22, 0.18), sunspots);
return (coreColor * limbDarkening + baseCol * coronaRim) * max(EmissiveIntensity, 0.1);
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_StarPhotosphere",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_STARFIELD, SHADER_PLANET],
        input_specs=[
            ("LocalNormal", local_n, ""),
            ("WorldNormal", wn, ""),
            ("ViewDir", cam_vec, ""),
            ("Color", p_color, "RGB"),
            ("TemperatureK", p_temp, ""),
            ("UseTemperature", p_use_temp, ""),
            ("EmissiveIntensity", p_intensity, ""),
            ("GranulationScale", p_scale, ""),
            ("TimeSec", time_node, ""),
        ],
    )
    _connect_prop(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    def _fallback(m):
        c = _make_vector_param(m, "Color", (1.0, 0.90, 0.72, 1.0), -420, -60)
        e = _make_scalar_param(m, "EmissiveIntensity", 4.5, -420, 120)
        mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -160, 0)
        _connect_expr(c, "RGB", mul, "A")
        _connect_expr(e, "", mul, "B")
        _connect_prop(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_planet():
    mat = _get_or_create_material("M_SpacewarPlanet")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)

    _wn, local_n = _make_world_to_local_normal(mat, -560, -240)
    p_primary = _make_vector_param(mat, "PrimaryColor", (0.08, 0.20, 0.42, 1.0), -560, -100)
    p_secondary = _make_vector_param(mat, "SecondaryColor", (0.46, 0.37, 0.25, 1.0), -560, 80)
    p_seed = _make_scalar_param(mat, "SeedOffset", 12.5, -560, 260)
    p_crater = _make_scalar_param(mat, "CraterStrength", 0.24, -560, 350)
    p_ocean = _make_scalar_param(mat, "OceanLevel", 0.48, -560, 440)
    p_volcanic = _make_scalar_param(mat, "VolcanicEmission", 0.0, -560, 530)
    p_metallic = _make_scalar_param(mat, "Metallic", 0.02, -260, 360)

    hlsl_code = """
float3 nUnit = normalize(UnitNormal + float3(1e-5, 0.0, 0.0));
FSWPlanetSurfaceOut surf = SW_EvaluatePlanetSurface(
    nUnit,
    PrimaryColor,
    SecondaryColor,
    SeedOffset,
    CraterStrength,
    OceanLevel,
    VolcanicEmission);
OutEmissive = surf.Emissive;
OutRoughness = surf.Roughness;
return surf.Albedo;
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_PlanetSurface",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_PLANET],
        input_specs=[
            ("UnitNormal", local_n, ""),
            ("PrimaryColor", p_primary, "RGB"),
            ("SecondaryColor", p_secondary, "RGB"),
            ("SeedOffset", p_seed, ""),
            ("CraterStrength", p_crater, ""),
            ("OceanLevel", p_ocean, ""),
            ("VolcanicEmission", p_volcanic, ""),
        ],
        additional_outputs=[
            ("OutEmissive", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
            ("OutRoughness", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(custom, "OutEmissive", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _connect_prop(custom, "OutRoughness", unreal.MaterialProperty.MP_ROUGHNESS)
    _connect_prop(p_metallic, "", unreal.MaterialProperty.MP_METALLIC)

    def _fallback(m):
        c1 = _make_vector_param(m, "PrimaryColor", (0.08, 0.20, 0.42, 1.0), -420, -120)
        c2 = _make_vector_param(m, "SecondaryColor", (0.46, 0.37, 0.25, 1.0), -420, 60)
        fres = MEL.create_material_expression(m, unreal.MaterialExpressionFresnel, -420, 220)
        lerp_node = MEL.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -180, -40)
        _connect_expr(c1, "RGB", lerp_node, "A")
        _connect_expr(c2, "RGB", lerp_node, "B")
        _connect_expr(fres, "", lerp_node, "Alpha")
        rough = _make_constant(m, 0.65, -180, 140)
        _connect_prop(lerp_node, "", unreal.MaterialProperty.MP_BASE_COLOR)
        _connect_prop(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_atmosphere():
    mat = _get_or_create_material("M_SpacewarAtmosphere")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", False)

    wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -560, -240)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -560, -130)
    p_sun = _make_vector_param(mat, "SunDir", (1.0, 0.0, 0.0, 1.0), -560, -20)
    p_rayleigh = _make_vector_param(mat, "RayleighColor", (0.25, 0.56, 1.0, 1.0), -560, 160)
    p_optical = _make_scalar_param(mat, "OpticalDepth", 1.45, -560, 340)
    p_mie = _make_scalar_param(mat, "MieFactor", 0.45, -560, 430)
    p_intensity = _make_scalar_param(mat, "Intensity", 2.2, -560, 520)
    c_one = _make_constant(mat, 1.0, -180, 220)

    hlsl_code = """
float3 nWorld = normalize(SurfaceNormal + float3(1e-5, 0.0, 0.0));
float3 vDir = normalize(ViewDir + float3(1e-5, 0.0, 0.0));
float3 sDir = normalize(SunDir + float3(1e-5, 0.0, 0.0));
float3 scatter = SW_EvaluateAtmosphereRim(
    nWorld,
    vDir,
    sDir,
    RayleighColor,
    max(OpticalDepth, 0.0),
    max(MieFactor, 0.0));
return scatter * max(Intensity, 0.0);
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_AtmosphereRim",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_ATMOSPHERE],
        input_specs=[
            ("SurfaceNormal", wn, ""),
            ("ViewDir", cam_vec, ""),
            ("SunDir", p_sun, "RGB"),
            ("RayleighColor", p_rayleigh, "RGB"),
            ("OpticalDepth", p_optical, ""),
            ("MieFactor", p_mie, ""),
            ("Intensity", p_intensity, ""),
        ],
    )
    _connect_prop(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _connect_prop(c_one, "", unreal.MaterialProperty.MP_OPACITY)

    def _fallback(m):
        ray = _make_vector_param(m, "RayleighColor", (0.25, 0.56, 1.0, 1.0), -420, -60)
        fres = MEL.create_material_expression(m, unreal.MaterialExpressionFresnel, -420, 120)
        mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -180, 0)
        _connect_expr(ray, "RGB", mul, "A")
        _connect_expr(fres, "", mul, "B")
        _connect_prop(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(_make_constant(m, 1.0, -180, 160), "", unreal.MaterialProperty.MP_OPACITY)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_black_hole():
    mat = _get_or_create_material("M_SpacewarBlackHole")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    uv_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -560, -200)
    p_center = _make_vector_param(mat, "CenterUV", (0.5, 0.5, 0.0, 0.0), -560, -80)
    p_rs = _make_scalar_param(mat, "SchwarzschildRadiusUV", 0.13, -560, 100)
    p_tilt = _make_scalar_param(mat, "DiskTiltY", 0.28, -560, 190)
    time_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -560, 280)
    p_intensity = _make_scalar_param(mat, "Intensity", 2.4, -560, 380)

    hlsl_code = """
FSWBlackHoleSample bh = SW_EvaluateBlackHoleLensing(
    UV,
    CenterUV.xy,
    max(SchwarzschildRadiusUV, 0.01),
    max(DiskTiltY, 0.08),
    TimeSec);
float3 diskGlow = bh.AccretionColor * max(Intensity, 0.1) * (1.0 - bh.ShadowMask * 0.96);
float diskAlpha = saturate(dot(bh.AccretionColor, float3(0.35, 0.45, 0.20)) * 0.75 + bh.PhotonRing);
OutOpacity = saturate(max(bh.ShadowMask, diskAlpha));
return diskGlow;
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_BlackHoleLensing",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_BLACKHOLE],
        input_specs=[
            ("UV", uv_node, ""),
            ("CenterUV", p_center, "RGB"),
            ("SchwarzschildRadiusUV", p_rs, ""),
            ("DiskTiltY", p_tilt, ""),
            ("TimeSec", time_node, ""),
            ("Intensity", p_intensity, ""),
        ],
        additional_outputs=[
            ("OutOpacity", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _connect_prop(custom, "OutOpacity", unreal.MaterialProperty.MP_OPACITY)

    def _fallback(m):
        fres = MEL.create_material_expression(m, unreal.MaterialExpressionFresnel, -420, -40)
        warm = _make_vector_param(m, "AccretionTint", (1.0, 0.52, 0.18, 1.0), -420, 120)
        mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -180, 0)
        _connect_expr(warm, "RGB", mul, "A")
        _connect_expr(fres, "", mul, "B")
        _connect_prop(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(_make_constant(m, 0.92, -180, 160), "", unreal.MaterialProperty.MP_OPACITY)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_starfield():
    mat = _get_or_create_material("M_SpacewarStarfield")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", False)
    MEL.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -620, -320)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -620, -220)
    time_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -620, -120)

    # Matches USpacewarStarfieldComponent::NumCustomDataFloats = 4: [0]=R, [1]=G, [2]=B, [3]=RelMag
    defaults = [(0, 1.0), (1, 0.96), (2, 0.90), (3, 1.0)]
    picd_nodes = []
    for idx, default_val in defaults:
        node = MEL.create_material_expression(
            mat, unreal.MaterialExpressionPerInstanceCustomData, -620, -10 + idx * 95
        )
        node.set_editor_property("data_index", idx)
        node.set_editor_property("const_default_value", float(default_val))
        picd_nodes.append(node)

    p_scint = _make_scalar_param(mat, "Scintillate", 0.0, -620, 390)
    p_bright = _make_scalar_param(mat, "BrightnessScale", 3.5, -620, 480)

    hlsl_code = """
float3 nWorld = normalize(WorldNormal + float3(1e-5, 0.0, 0.0));
float3 vDir = normalize(ViewDir + float3(1e-5, 0.0, 0.0));
float ndotv = saturate(dot(nWorld, vDir));
float radial = sqrt(max(1.0 - ndotv * ndotv, 0.0));
float2 centeredUV = float2(radial * 0.85, 0.0);
float3 starColor = max(float3(StarR, StarG, StarB), float3(0.02, 0.02, 0.02));
float seedHash = frac(StarR * 13.7 + StarG * 29.3 + StarB * 47.1 + RelMag * 7.9);
float3 rad = SW_EvaluateStarRadiance(
    centeredUV,
    starColor,
    max(RelMag, 0.1),
    TimeSec,
    seedHash,
    Scintillate);
return rad * max(BrightnessScale, 0.1);
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_StarfieldInstance",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_STARFIELD],
        input_specs=[
            ("WorldNormal", wn, ""),
            ("ViewDir", cam_vec, ""),
            ("StarR", picd_nodes[0], ""),
            ("StarG", picd_nodes[1], ""),
            ("StarB", picd_nodes[2], ""),
            ("RelMag", picd_nodes[3], ""),
            ("TimeSec", time_node, ""),
            ("Scintillate", p_scint, ""),
            ("BrightnessScale", p_bright, ""),
        ],
    )
    _connect_prop(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    def _fallback(m):
        MEL.set_base_material_usage(m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
        col = _make_vector_param(m, "Color", (1.0, 0.96, 0.90, 1.0), -420, -60)
        b = _make_scalar_param(m, "BrightnessScale", 3.5, -420, 120)
        mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -180, 0)
        _connect_expr(col, "RGB", mul, "A")
        _connect_expr(b, "", mul, "B")
        _connect_prop(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_ring():
    mat = _get_or_create_material("M_SpacewarRing")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", True)

    uv_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -560, -220)
    p_color = _make_vector_param(mat, "Color", (0.84, 0.78, 0.68, 1.0), -560, -100)
    p_inner = _make_scalar_param(mat, "InnerRadiusRatio", 0.48, -560, 80)
    p_outer = _make_scalar_param(mat, "OuterRadiusRatio", 0.98, -560, 170)
    p_optical = _make_scalar_param(mat, "OpticalDepth", 0.78, -560, 260)
    p_seed = _make_scalar_param(mat, "SeedOffset", 3.7, -560, 350)
    c_rough = _make_constant(mat, 0.78, -180, 280)

    hlsl_code = """
float2 centered = (UV - float2(0.5, 0.5)) * 2.0;
float r = length(centered);
float innerR = clamp(InnerRadiusRatio, 0.1, 0.85);
float outerR = clamp(OuterRadiusRatio, innerR + 0.05, 1.0);
float normR = saturate((r - innerR) / max(outerR - innerR, 1e-4));

float innerMask = smoothstep(innerR, innerR + 0.035, r);
float outerMask = 1.0 - smoothstep(outerR - 0.04, outerR, r);
float bandMask = innerMask * outerMask;

float fineBands = 0.55 + 0.45 * sin(normR * 78.0 + SeedOffset * 4.1);
float coarseNoise = SW_ValueNoise3D(float3(normR * 14.0 + SeedOffset, SeedOffset * 0.7, 1.3));
float gapDelta = (normR - 0.62) * 26.0;
float cassiniGap = 1.0 - 0.82 * exp(-(gapDelta * gapDelta));
float density = saturate((0.35 + 0.65 * coarseNoise) * (0.65 + 0.35 * fineBands)) * cassiniGap;

float3 ringAlbedo = Color * lerp(0.68, 1.18, coarseNoise) * lerp(0.85, 1.10, fineBands);
OutEmissive = ringAlbedo * 0.20 * density * bandMask;
OutOpacity = saturate(density * bandMask * clamp(OpticalDepth, 0.05, 1.0));
return ringAlbedo;
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_PlanetaryRing",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_PLANET],
        input_specs=[
            ("UV", uv_node, ""),
            ("Color", p_color, "RGB"),
            ("InnerRadiusRatio", p_inner, ""),
            ("OuterRadiusRatio", p_outer, ""),
            ("OpticalDepth", p_optical, ""),
            ("SeedOffset", p_seed, ""),
        ],
        additional_outputs=[
            ("OutEmissive", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
            ("OutOpacity", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(custom, "OutEmissive", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _connect_prop(custom, "OutOpacity", unreal.MaterialProperty.MP_OPACITY)
    _connect_prop(c_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    def _fallback(m):
        c = _make_vector_param(m, "Color", (0.84, 0.78, 0.68, 1.0), -420, -60)
        op = _make_scalar_param(m, "OpticalDepth", 0.65, -420, 120)
        _connect_prop(c, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        _connect_prop(op, "", unreal.MaterialProperty.MP_OPACITY)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_nebula():
    mat = _get_or_create_material("M_SpacewarNebula")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    local_pos = MEL.create_material_expression(mat, unreal.MaterialExpressionLocalPosition, -620, -340)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -880, -240)
    cam_local = _make_world_to_local_vector(mat, cam_vec, -620, -240)
    time_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -620, -140)

    p_primary = _make_vector_param(mat, "PrimaryColor", (0.12, 0.36, 0.72, 1.0), -620, -40)
    p_secondary = _make_vector_param(mat, "SecondaryColor", (0.58, 0.16, 0.34, 1.0), -620, 130)
    p_filament = _make_vector_param(mat, "FilamentColor", (1.0, 0.62, 0.28, 1.0), -620, 300)
    p_light_dir = _make_vector_param(mat, "LightDir", (0.75, -0.55, 0.35, 1.0), -620, 470)
    p_density = _make_scalar_param(mat, "DensityScale", 1.45, -620, 640)
    p_absorb = _make_scalar_param(mat, "AbsorptionCoeff", 1.85, -620, 730)
    p_g = _make_scalar_param(mat, "AnisotropyG", 0.55, -620, 820)
    p_seed = _make_scalar_param(mat, "SeedOffset", 7.3, -620, 910)
    p_steps = _make_scalar_param(mat, "MaxSteps", 20.0, -620, 1000)
    p_intensity = _make_scalar_param(mat, "Intensity", 1.85, -620, 1090)
    p_radius = _make_scalar_param(mat, "SphereRadiusCm", 50.0, -620, 1180)

    hlsl_code = """
float3 pSurface = LocalPos / max(SphereRadiusCm, 1.0);
float3 rayDir = normalize(-ViewDirLocal + float3(1e-5, 0.0, 0.0));
if (dot(pSurface, rayDir) > 0.0)
{
    rayDir = -rayDir;
}
FSWNebulaSample neb = SW_EvaluateVolumetricNebula(
    pSurface * 0.995,
    rayDir,
    LightDir,
    PrimaryColor,
    SecondaryColor,
    FilamentColor,
    DensityScale,
    AbsorptionCoeff,
    AnisotropyG,
    SeedOffset,
    TimeSec,
    MaxSteps);
OutOpacity = saturate(neb.Opacity * 0.92);
return neb.Radiance * max(Intensity, 0.1);
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_VolumetricNebula",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_NEBULA],
        input_specs=[
            ("LocalPos", local_pos, ""),
            ("ViewDirLocal", cam_local, ""),
            ("LightDir", p_light_dir, "RGB"),
            ("PrimaryColor", p_primary, "RGB"),
            ("SecondaryColor", p_secondary, "RGB"),
            ("FilamentColor", p_filament, "RGB"),
            ("DensityScale", p_density, ""),
            ("AbsorptionCoeff", p_absorb, ""),
            ("AnisotropyG", p_g, ""),
            ("SeedOffset", p_seed, ""),
            ("TimeSec", time_node, ""),
            ("MaxSteps", p_steps, ""),
            ("Intensity", p_intensity, ""),
            ("SphereRadiusCm", p_radius, ""),
        ],
        additional_outputs=[
            ("OutOpacity", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _connect_prop(custom, "OutOpacity", unreal.MaterialProperty.MP_OPACITY)

    def _fallback(m):
        c1 = _make_vector_param(m, "PrimaryColor", (0.12, 0.36, 0.72, 1.0), -420, -80)
        fres = MEL.create_material_expression(m, unreal.MaterialExpressionFresnel, -420, 100)
        mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -180, 0)
        _connect_expr(c1, "RGB", mul, "A")
        _connect_expr(fres, "", mul, "B")
        _connect_prop(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(_make_constant(m, 0.35, -180, 160), "", unreal.MaterialProperty.MP_OPACITY)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_interior_hull():
    """Matte ceramic-titanium spacecraft bulkhead panels with micro-panel seams & fastener detail."""
    mat = _get_or_create_material("M_SpacewarInteriorHull")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)

    local_pos = MEL.create_material_expression(mat, unreal.MaterialExpressionLocalPosition, -620, -300)
    _wn, local_n = _make_world_to_local_normal(mat, -620, -200)
    obj_bounds = MEL.create_material_expression(mat, unreal.MaterialExpressionObjectBounds, -620, -100)

    p_color = _make_vector_param(mat, "Color", (0.26, 0.29, 0.33, 1.0), -620, 10)
    p_panel_scale = _make_scalar_param(mat, "PanelScale", 0.012, -620, 180)
    p_seam_width = _make_scalar_param(mat, "SeamWidth", 0.032, -620, 270)
    p_metallic = _make_scalar_param(mat, "Metallic", 0.26, -620, 360)
    p_roughness = _make_scalar_param(mat, "Roughness", 0.54, -620, 450)
    p_emissive = _make_scalar_param(mat, "EmissiveBoost", 0.0, -620, 540)

    hlsl_code = """
float3 scaleFactor = max(ObjBounds / 50.0, float3(0.08, 0.08, 0.08));
float3 posCm = LocalPos * scaleFactor;
float3 absN = abs(normalize(LocalNormal + float3(1e-5, 0.0, 0.0)));

// Tri-planar physical UV in cm so walls/bulkheads/consoles never stretch or show checker tiles
float2 planeUV = (absN.z > absN.x && absN.z > absN.y) ? posCm.xy :
                 ((absN.x > absN.y) ? posCm.yz : posCm.xz);

float2 tileCoord = planeUV * max(PanelScale, 0.001);
float2 tileId = floor(tileCoord);
float2 f = frac(tileCoord);
float edgeDist = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y));

float seamW = clamp(SeamWidth, 0.005, 0.12);
float seamMask = 1.0 - smoothstep(seamW * 0.45, seamW, edgeDist);
float bevelHighlight = smoothstep(seamW, seamW * 2.2, edgeDist) * (1.0 - smoothstep(seamW * 2.2, seamW * 3.8, edgeDist));

// Subtle recessed aerospace panel fasteners at tile corners
float2 cornerDelta = abs(f - 0.5) - 0.41;
float rivetDist = length(cornerDelta);
float rivetMask = 1.0 - smoothstep(0.012, 0.024, rivetDist);

// Per-panel subtle ceramic-titanium tone variation & micro-brushed grain
float panelHash = SW_Hash31(float3(tileId.x, tileId.y, 3.7));
float microGrain = SW_ValueNoise3D(posCm * 0.18 + float3(1.1, 2.3, 4.7));
float brushStreak = SW_ValueNoise3D(float3(planeUV.x * 0.35, planeUV.y * 0.06, 2.1));

float toneShift = lerp(0.93, 1.07, panelHash) * lerp(0.95, 1.05, microGrain);
float3 baseCol = Color * toneShift;
baseCol = lerp(baseCol, baseCol * 0.36, seamMask);
baseCol += baseCol * bevelHighlight * 0.12;
baseCol = lerp(baseCol, baseCol * 0.52, rivetMask * 0.75);

OutMetallic = saturate(Metallic + (brushStreak - 0.5) * 0.10 - seamMask * 0.15);
OutRoughness = saturate(Roughness + (microGrain - 0.5) * 0.14 + seamMask * 0.28);
OutEmissive = baseCol * max(EmissiveBoost, 0.0);
return baseCol;
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_InteriorHullPBR",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_PLANET],
        input_specs=[
            ("LocalPos", local_pos, ""),
            ("LocalNormal", local_n, ""),
            ("ObjBounds", obj_bounds, ""),
            ("Color", p_color, "RGB"),
            ("PanelScale", p_panel_scale, ""),
            ("SeamWidth", p_seam_width, ""),
            ("Metallic", p_metallic, ""),
            ("Roughness", p_roughness, ""),
            ("EmissiveBoost", p_emissive, ""),
        ],
        additional_outputs=[
            ("OutMetallic", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
            ("OutRoughness", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
            ("OutEmissive", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(custom, "OutMetallic", unreal.MaterialProperty.MP_METALLIC)
    _connect_prop(custom, "OutRoughness", unreal.MaterialProperty.MP_ROUGHNESS)
    _connect_prop(custom, "OutEmissive", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    def _fallback(m):
        c = _make_vector_param(m, "Color", (0.26, 0.29, 0.33, 1.0), -420, -80)
        met = _make_scalar_param(m, "Metallic", 0.26, -420, 80)
        rgh = _make_scalar_param(m, "Roughness", 0.54, -420, 170)
        _connect_prop(c, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        _connect_prop(met, "", unreal.MaterialProperty.MP_METALLIC)
        _connect_prop(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_interior_deck():
    """Dark anti-slip grated steel spacecraft deck plating with recessed ribs & plate seams."""
    mat = _get_or_create_material("M_SpacewarInteriorDeck")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)

    local_pos = MEL.create_material_expression(mat, unreal.MaterialExpressionLocalPosition, -620, -280)
    _wn, local_n = _make_world_to_local_normal(mat, -620, -180)
    obj_bounds = MEL.create_material_expression(mat, unreal.MaterialExpressionObjectBounds, -620, -80)

    p_color = _make_vector_param(mat, "Color", (0.11, 0.13, 0.16, 1.0), -620, 30)
    p_grate_scale = _make_scalar_param(mat, "GrateScale", 0.055, -620, 200)
    p_metallic = _make_scalar_param(mat, "Metallic", 0.68, -620, 290)
    p_roughness = _make_scalar_param(mat, "Roughness", 0.40, -620, 380)

    hlsl_code = """
float3 scaleFactor = max(ObjBounds / 50.0, float3(0.08, 0.08, 0.08));
float3 posCm = LocalPos * scaleFactor;
float3 absN = abs(normalize(LocalNormal + float3(1e-5, 0.0, 0.0)));

float2 deckUV = (absN.z > 0.5) ? posCm.xy : ((absN.x > absN.y) ? posCm.yz : posCm.xz);

// Large structural deck plate grid (~100 cm plates)
float2 plateF = frac(deckUV * 0.01);
float plateEdge = min(min(plateF.x, 1.0 - plateF.x), min(plateF.y, 1.0 - plateF.y));
float plateSeam = 1.0 - smoothstep(0.012, 0.026, plateEdge);

// Anti-slip steel grating + diamond tread bumps
float2 gUV = frac(deckUV * max(GrateScale, 0.005));
float barX = 1.0 - smoothstep(0.10, 0.18, min(gUV.x, 1.0 - gUV.x));
float barY = 1.0 - smoothstep(0.10, 0.18, min(gUV.y, 1.0 - gUV.y));
float grateRib = saturate(max(barX, barY));

float2 diag = abs(gUV - 0.5);
float diamond = 1.0 - smoothstep(0.16, 0.24, diag.x + diag.y);
float raisedSteel = saturate(max(grateRib, diamond * 0.65));

float wearNoise = SW_ValueNoise3D(posCm * 0.08 + float3(4.2, 1.9, 0.7));
float3 recessCol = Color * 0.34;
float3 ribCol = Color * lerp(1.05, 1.38, wearNoise);
float3 deckCol = lerp(recessCol, ribCol, raisedSteel);
deckCol = lerp(deckCol, Color * 0.22, plateSeam);

OutMetallic = saturate(lerp(0.24, Metallic + 0.14, raisedSteel) * (1.0 - plateSeam * 0.5));
OutRoughness = saturate(lerp(0.78, Roughness - 0.06, raisedSteel) + (wearNoise - 0.5) * 0.10);
return deckCol;
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_InteriorDeckPBR",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        include_paths=[SHADER_PLANET],
        input_specs=[
            ("LocalPos", local_pos, ""),
            ("LocalNormal", local_n, ""),
            ("ObjBounds", obj_bounds, ""),
            ("Color", p_color, "RGB"),
            ("GrateScale", p_grate_scale, ""),
            ("Metallic", p_metallic, ""),
            ("Roughness", p_roughness, ""),
        ],
        additional_outputs=[
            ("OutMetallic", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
            ("OutRoughness", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(custom, "OutMetallic", unreal.MaterialProperty.MP_METALLIC)
    _connect_prop(custom, "OutRoughness", unreal.MaterialProperty.MP_ROUGHNESS)

    def _fallback(m):
        c = _make_vector_param(m, "Color", (0.11, 0.13, 0.16, 1.0), -420, -80)
        met = _make_scalar_param(m, "Metallic", 0.68, -420, 80)
        rgh = _make_scalar_param(m, "Roughness", 0.40, -420, 170)
        _connect_prop(c, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        _connect_prop(met, "", unreal.MaterialProperty.MP_METALLIC)
        _connect_prop(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_interior_emissive():
    """Glowing amber/teal avionics strips, reactor plasma & color-coded conduits."""
    mat = _get_or_create_material("M_SpacewarInteriorEmissive")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)

    uv_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -560, -200)
    time_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -560, -100)
    p_color = _make_vector_param(mat, "Color", (0.18, 0.88, 0.78, 1.0), -560, 0)
    p_intensity = _make_scalar_param(mat, "EmissiveIntensity", 3.2, -560, 170)
    p_pulse = _make_scalar_param(mat, "PulseSpeed", 0.0, -560, 260)
    p_scan = _make_scalar_param(mat, "ScanlineDensity", 18.0, -560, 350)
    c_met = _make_constant(mat, 0.15, -180, 220)
    c_rgh = _make_constant(mat, 0.24, -180, 300)

    hlsl_code = """
float scan = 0.88 + 0.12 * sin(UV.y * max(ScanlineDensity, 1.0) * 6.2831853);
float edgeDist = min(min(UV.x, 1.0 - UV.x), min(UV.y, 1.0 - UV.y));
float bezel = smoothstep(0.015, 0.06, edgeDist);
float pulse = (PulseSpeed > 0.01) ? (0.62 + 0.38 * sin(TimeSec * PulseSpeed * 6.2831853)) : 1.0;

float3 baseCol = Color * lerp(0.28, 0.85, bezel);
OutEmissive = Color * max(EmissiveIntensity, 0.0) * scan * pulse * lerp(0.35, 1.12, bezel);
return baseCol;
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_InteriorEmissive",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        input_specs=[
            ("UV", uv_node, ""),
            ("TimeSec", time_node, ""),
            ("Color", p_color, "RGB"),
            ("EmissiveIntensity", p_intensity, ""),
            ("PulseSpeed", p_pulse, ""),
            ("ScanlineDensity", p_scan, ""),
        ],
        additional_outputs=[
            ("OutEmissive", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(custom, "OutEmissive", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _connect_prop(c_met, "", unreal.MaterialProperty.MP_METALLIC)
    _connect_prop(c_rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

    def _fallback(m):
        c = _make_vector_param(m, "Color", (0.18, 0.88, 0.78, 1.0), -420, -60)
        e = _make_scalar_param(m, "EmissiveIntensity", 3.2, -420, 120)
        mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -180, 0)
        _connect_expr(c, "RGB", mul, "A")
        _connect_expr(e, "", mul, "B")
        _connect_prop(c, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        _connect_prop(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def build_m_spacewar_interior_glass():
    """Translucent dark-tinted cockpit canopy glass with aerospace Fresnel reflection sheen."""
    mat = _get_or_create_material("M_SpacewarInteriorGlass")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -560, -220)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -560, -120)
    p_color = _make_vector_param(mat, "Color", (0.06, 0.15, 0.22, 1.0), -560, -10)
    p_base_op = _make_scalar_param(mat, "Opacity", 0.16, -560, 160)
    p_fres_op = _make_scalar_param(mat, "FresnelOpacity", 0.46, -560, 250)
    p_spec_tint = _make_scalar_param(mat, "SpecularTint", 0.55, -560, 340)

    hlsl_code = """
float3 nWorld = normalize(WorldNormal + float3(1e-5, 0.0, 0.0));
float3 vDir = normalize(ViewDir + float3(1e-5, 0.0, 0.0));
float ndotv = abs(dot(nWorld, vDir));
float fresnel = pow(max(1.0 - ndotv, 1e-4), 3.4);

float3 canopyGlow = lerp(Color * 0.45, Color * 1.45 + float3(0.18, 0.30, 0.38) * max(SpecularTint, 0.0), fresnel);
OutOpacity = saturate(clamp(BaseOpacity, 0.02, 0.85) + fresnel * clamp(FresnelOpacity, 0.0, 0.90));
return canopyGlow;
""".strip()

    custom = _make_custom_node(
        mat,
        description="SW_InteriorCanopyGlass",
        code=hlsl_code,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        input_specs=[
            ("WorldNormal", wn, ""),
            ("ViewDir", cam_vec, ""),
            ("Color", p_color, "RGB"),
            ("BaseOpacity", p_base_op, ""),
            ("FresnelOpacity", p_fres_op, ""),
            ("SpecularTint", p_spec_tint, ""),
        ],
        additional_outputs=[
            ("OutOpacity", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        ],
    )
    _connect_prop(custom, "return", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _connect_prop(custom, "OutOpacity", unreal.MaterialProperty.MP_OPACITY)

    def _fallback(m):
        c = _make_vector_param(m, "Color", (0.06, 0.15, 0.22, 1.0), -420, -60)
        op = _make_scalar_param(m, "Opacity", 0.22, -420, 120)
        _connect_prop(c, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(op, "", unreal.MaterialProperty.MP_OPACITY)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def generate_all_materials():
    """Creates and compiles all 11 SPACEWAR materials under /Game/Spacewar/Materials/."""
    _log(f"Authoring procedural DX12/SM6 celestial & PBR interior materials in {MATERIALS_DIR}...")
    materials = {
        "M_SpacewarStar": build_m_spacewar_star(),
        "M_SpacewarPlanet": build_m_spacewar_planet(),
        "M_SpacewarAtmosphere": build_m_spacewar_atmosphere(),
        "M_SpacewarBlackHole": build_m_spacewar_black_hole(),
        "M_SpacewarStarfield": build_m_spacewar_starfield(),
        "M_SpacewarRing": build_m_spacewar_ring(),
        "M_SpacewarNebula": build_m_spacewar_nebula(),
        "M_SpacewarInteriorHull": build_m_spacewar_interior_hull(),
        "M_SpacewarInteriorDeck": build_m_spacewar_interior_deck(),
        "M_SpacewarInteriorEmissive": build_m_spacewar_interior_emissive(),
        "M_SpacewarInteriorGlass": build_m_spacewar_interior_glass(),
    }
    _log(f"Created/updated {len(materials)} materials: {', '.join(materials.keys())}")
    return materials


# ---------------------------------------------------------------------------
# Playable Deep-Space Map Generation (/Game/Spacewar/Maps/L_Dorvi293)
# ---------------------------------------------------------------------------

def _look_at_rotator(origin: unreal.Vector, target: unreal.Vector) -> unreal.Rotator:
    dx = target.x - origin.x
    dy = target.y - origin.y
    dz = target.z - origin.z
    horiz = math.hypot(dx, dy)
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, max(horiz, 1e-4)))
    return unreal.Rotator(0.0, pitch, yaw)


def generate_dorvi293_map() -> bool:
    """
    Creates the dark deep-space playable level /Game/Spacewar/Maps/L_Dorvi293:
    - Blank non-partitioned world (no daytime sky atmosphere, fog, clouds, sun, or floor)
    - Zero-G WorldSettings
    - Unbound deep-space PostProcessVolume (locked dark-space exposure + HDR star bloom)
    - PlayerStart positioned cleanly outside Dorvi-293 A photosphere looking toward the star
    - Preview CameraActor framed on Dorvi-293 origin
    """
    if not EAL.does_directory_exist(MAPS_DIR):
        EAL.make_directory(MAPS_DIR)

    _log(f"Creating/updating deep-space playable map {DORVI293_MAP_PATH}...")
    level_sub = _get_level_editor_subsystem()
    if EAL.does_asset_exist(DORVI293_MAP_PATH):
        if level_sub is not None:
            ok = level_sub.load_level(DORVI293_MAP_PATH)
        else:
            ok = unreal.EditorLevelLibrary.load_level(DORVI293_MAP_PATH)
        if not ok:
            raise RuntimeError(f"Failed to load existing level at {DORVI293_MAP_PATH}")
        # Clean previously authored level actors so regenerating L_Dorvi293 stays strictly idempotent.
        rebuild_classes = (
            unreal.PostProcessVolume,
            unreal.PlayerStart,
            unreal.CameraActor,
        )
        for actor in _get_all_level_actors():
            if isinstance(actor, rebuild_classes):
                _destroy_actor(actor)
    else:
        if level_sub is not None:
            ok = level_sub.new_level(DORVI293_MAP_PATH, is_partitioned_world=False)
        else:
            ok = unreal.EditorLevelLibrary.new_level(DORVI293_MAP_PATH)
        if not ok:
            raise RuntimeError(f"Failed to create blank level at {DORVI293_MAP_PATH}")

    # Guarantee zero daytime sky, fog, clouds, or floor actors exist in the blank map.
    unwanted_classes = (
        unreal.SkyAtmosphere,
        unreal.ExponentialHeightFog,
        unreal.DirectionalLight,
        unreal.SkyLight,
        unreal.VolumetricCloud,
    )
    for actor in _get_all_level_actors():
        if isinstance(actor, unwanted_classes):
            _log(f"Removing unwanted default atmosphere/light actor: {actor.get_name()}")
            _destroy_actor(actor)

    # Configure zero-G WorldSettings (GameMode resolves to GlobalDefaultGameMode=/Script/Spacewar.SpacewarGameMode).
    world = _get_editor_world()
    if world is not None:
        ws = world.get_world_settings()
        if ws is not None:
            ws.set_editor_property("global_gravity_set", True)
            ws.set_editor_property("global_gravity_z", 0.0)

    # 1. Unbound deep-space PostProcessVolume: prevents pure black vacuum from greying out via auto-exposure.
    pp_volume = _spawn_actor(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 0.0))
    if pp_volume is not None:
        pp_volume.set_actor_label("SpacewarDeepSpacePostProcess")
        pp_volume.set_editor_property("unbound", True)
        pp_volume.set_editor_property("enabled", True)
        pp_volume.set_editor_property("priority", 10.0)

        pp_settings = pp_volume.get_editor_property("settings")
        pp_settings.set_editor_property("override_auto_exposure_method", True)
        pp_settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM)
        pp_settings.set_editor_property("override_auto_exposure_min_brightness", True)
        pp_settings.set_editor_property("auto_exposure_min_brightness", 0.45)
        pp_settings.set_editor_property("override_auto_exposure_max_brightness", True)
        pp_settings.set_editor_property("auto_exposure_max_brightness", 2.0)
        pp_settings.set_editor_property("override_auto_exposure_bias", True)
        pp_settings.set_editor_property("auto_exposure_bias", 0.0)
        pp_settings.set_editor_property("override_bloom_intensity", True)
        pp_settings.set_editor_property("bloom_intensity", 0.75)
        pp_settings.set_editor_property("override_bloom_threshold", True)
        pp_settings.set_editor_property("bloom_threshold", 1.0)
        pp_settings.set_editor_property("override_vignette_intensity", True)
        pp_settings.set_editor_property("vignette_intensity", 0.25)
        pp_volume.set_editor_property("settings", pp_settings)

    # 2. PlayerStart outside Dorvi-293 A photosphere, facing the primary star and orbital plane.
    start_loc = unreal.Vector(-85000.0, -28000.0, 14000.0)
    start_rot = _look_at_rotator(start_loc, unreal.Vector(0.0, 0.0, 0.0))
    player_start = _spawn_actor(unreal.PlayerStart, start_loc, start_rot)
    if player_start is not None:
        player_start.set_actor_label("SpacewarPlayerStart")

    # 3. Bookmark CameraActor for editor framing & high-res viewport screenshots.
    preview_cam = _spawn_actor(unreal.CameraActor, start_loc, start_rot)
    if preview_cam is not None:
        preview_cam.set_actor_label("Dorvi293_PreviewCamera")

    # Save level explicitly (EditorAssetLibrary.save_directory does not save Level packages).
    if level_sub is not None:
        saved = level_sub.save_current_level()
    else:
        saved = unreal.EditorLevelLibrary.save_current_level()
    if not saved:
        raise RuntimeError(f"Failed to save level {DORVI293_MAP_PATH}")

    _log(f"Saved deep-space map {DORVI293_MAP_PATH} (PlayerStart + unbound deep-space PostProcessVolume).")
    return True


def save_spacewar_assets() -> bool:
    """Saves all non-level assets under /Game/Spacewar via EditorAssetLibrary.save_directory."""
    saved = EAL.save_directory("/Game/Spacewar", only_if_is_dirty=False, recursive=True)
    _log(f"EditorAssetLibrary.save_directory('/Game/Spacewar') -> {saved}")
    return bool(saved)


# ---------------------------------------------------------------------------
# GPU Screenshot & High-Res Frame Capture Helpers (RTX 4050 / DX12)
# ---------------------------------------------------------------------------

def capture_scene_to_png(
    world,
    location: unreal.Vector,
    rotation: unreal.Rotator,
    output_png_path: str,
    width: int = 1920,
    height: int = 1080,
    fov_deg: float = 60.0,
) -> str:
    """
    Synchronously renders a tonemapped LDR frame on GPU via SceneCapture2D +
    UTextureRenderTarget2D and exports a PNG to output_png_path. Works in both
    interactive Editor and headless -AllowCommandletRendering commandlet runs.
    """
    if world is None:
        raise RuntimeError("capture_scene_to_png requires a valid UWorld.")

    out_abs = os.path.abspath(output_png_path)
    out_dir = os.path.dirname(out_abs)
    out_name = os.path.basename(out_abs)
    if not out_name.lower().endswith(".png"):
        out_name += ".png"
        out_abs += ".png"
    os.makedirs(out_dir, exist_ok=True)

    rt = unreal.RenderingLibrary.create_render_target2d(
        world,
        int(width),
        int(height),
        unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB,
        unreal.LinearColor(0.0, 0.0, 0.0, 1.0),
        False,
        False,
    )
    if rt is None:
        raise RuntimeError("Failed to create UTextureRenderTarget2D for screenshot capture.")

    capture_actor = _spawn_actor(unreal.SceneCapture2D, location, rotation, transient=True)
    if capture_actor is None:
        raise RuntimeError("Failed to spawn transient ASceneCapture2D.")

    try:
        comp = capture_actor.capture_component2d
        comp.set_editor_property("texture_target", rt)
        comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        comp.set_editor_property("fov_angle", float(fov_deg))
        comp.set_editor_property("capture_every_frame", False)
        comp.set_editor_property("capture_on_movement", False)
        comp.set_editor_property("always_persist_rendering_state", True)

        # Warm-up capture so exposure/taa/lumen state converges cleanly before final frame.
        comp.capture_scene()
        comp.capture_scene()
        unreal.RenderingLibrary.export_render_target(world, rt, out_dir, out_name)
    finally:
        _destroy_actor(capture_actor)

    if not os.path.isfile(out_abs):
        raise RuntimeError(f"Expected rendered PNG was not written to {out_abs}")
    _log(f"Captured GPU frame ({width}x{height}) -> {out_abs}")
    return out_abs


def capture_highres_viewport_screenshot(
    output_path: str,
    res_x: int = 1920,
    res_y: int = 1080,
    camera_actor=None,
    delay: float = 0.25,
):
    """
    Queues an interactive Editor viewport high-res screenshot via
    unreal.AutomationLibrary.take_high_res_screenshot (requires an active Editor viewport).
    Returns the UAutomationEditorTask handle.
    """
    os.makedirs(os.path.dirname(os.path.abspath(output_path)), exist_ok=True)
    return unreal.AutomationLibrary.take_high_res_screenshot(
        int(res_x),
        int(res_y),
        os.path.abspath(output_path),
        camera_actor,
        False,
        False,
        unreal.ComparisonTolerance.LOW,
        "",
        float(delay),
        True,
    )


def _spawn_transient_mesh(mesh_asset, material, location, rotation, scale, label: str):
    actor = _spawn_actor(unreal.StaticMeshActor, location, rotation, transient=True)
    actor.set_actor_label(label)
    smc = actor.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.MOVABLE)
    smc.set_static_mesh(mesh_asset)
    smc.set_cast_shadow(False)
    if material is not None:
        smc.set_material(0, material)
    actor.set_actor_scale3d(scale)
    return actor


def _create_mid(world, parent_mat):
    if parent_mat is None:
        return None
    return unreal.MaterialLibrary.create_dynamic_material_instance(world, parent_mat)


def _kelvin_to_linear_rgb_py(temp_k: float):
    t = max(1000.0, min(40000.0, temp_k)) * 0.01
    if t <= 66.0:
        r = 255.0
        g = 99.4708025861 * math.log(max(t, 1.0)) - 161.1195681661
        b = 0.0 if t <= 19.0 else (138.5177312231 * math.log(max(t - 10.0, 1.0)) - 305.0447927307)
    else:
        r = 329.698727446 * (max(t - 60.0, 0.01) ** -0.1332047592)
        g = 288.1221695283 * (max(t - 60.0, 0.01) ** -0.0755148492)
        b = 255.0
    sr = max(0.0, min(1.0, r / 255.0))
    sg = max(0.0, min(1.0, g / 255.0))
    sb = max(0.0, min(1.0, b / 255.0))
    return sr ** 2.2, sg ** 2.2, sb ** 2.2


def capture_dorvi293_screenshots(output_dir: str, width: int = 1920, height: int = 1080):
    """
    Captures live GPU-rendered RTX 4050 PNG frames showcasing Dorvi-293 using the
    authored /Game/Spacewar/Materials/M_Spacewar* shaders (star, pulsar, ringed planet
    with atmosphere rim, volcanic world, black-hole gravitational anomaly, and instanced
    spectral starfield). Spawns purely transient showcase actors and destroys them
    immediately after capture so L_Dorvi293.umap remains untouched.
    """
    world = _get_editor_world()
    if world is None:
        raise RuntimeError("No active editor UWorld available for screenshot capture.")

    sphere = EAL.load_asset("/Engine/BasicShapes/Sphere")
    cylinder = EAL.load_asset("/Engine/BasicShapes/Cylinder")
    plane = EAL.load_asset("/Engine/BasicShapes/Plane")

    m_star = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarStar")
    m_planet = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarPlanet")
    m_atmo = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarAtmosphere")
    m_bh = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarBlackHole")
    m_starfield = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarStarfield")
    m_ring = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarRing")

    # Guarantee every authored material has its DX12 SM6 shader map compiled before GPU capture.
    for mat_asset in (m_star, m_planet, m_atmo, m_bh, m_starfield, m_ring):
        if mat_asset is not None:
            _recompile_material_safe(mat_asset)

    spawned = []
    captured_paths = []
    os.makedirs(os.path.abspath(output_dir), exist_ok=True)

    try:
        # 1. Primary Star Dorvi-293 A + point light illuminating the showcase orbital plane
        star_loc = unreal.Vector(4200.0, -2400.0, 900.0)
        star_mid = _create_mid(world, m_star)
        if star_mid:
            star_mid.set_vector_parameter_value("Color", unreal.LinearColor(1.0, 0.84, 0.56, 1.0))
            star_mid.set_scalar_parameter_value("EmissiveIntensity", 5.0)
        spawned.append(
            _spawn_transient_mesh(
                sphere, star_mid or m_star, star_loc, unreal.Rotator(0, 0, 0), unreal.Vector(14.0, 14.0, 14.0), "Preview_Dorvi293A"
            )
        )

        star_light = _spawn_actor(unreal.PointLight, star_loc, transient=True)
        if star_light is not None:
            plc = star_light.point_light_component
            plc.set_mobility(unreal.ComponentMobility.MOVABLE)
            plc.set_editor_property("use_inverse_squared_falloff", False)
            plc.set_editor_property("light_falloff_exponent", 1.2)
            plc.set_intensity(14.0)
            plc.set_attenuation_radius(50000.0)
            plc.set_light_color(unreal.LinearColor(1.0, 0.90, 0.74, 1.0))
            spawned.append(star_light)

        # 2. Companion Pulsar Dorvi-293 B (cyan-white compact remnant)
        pulsar_loc = unreal.Vector(6400.0, 2900.0, 1500.0)
        pulsar_mid = _create_mid(world, m_star)
        if pulsar_mid:
            pulsar_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.35, 0.82, 1.0, 1.0))
            pulsar_mid.set_scalar_parameter_value("EmissiveIntensity", 6.5)
            pulsar_mid.set_scalar_parameter_value("GranulationScale", 11.0)
        spawned.append(
            _spawn_transient_mesh(
                sphere, pulsar_mid or m_star, pulsar_loc, unreal.Rotator(0, 0, 0), unreal.Vector(4.5, 4.5, 4.5), "Preview_Dorvi293B_Pulsar"
            )
        )

        # 3. Hero Ringed Terrestrial/Ocean Planet + Atmospheric Scattering Shell + Banded Ring
        planet_loc = unreal.Vector(0.0, 0.0, 0.0)
        planet_mid = _create_mid(world, m_planet)
        if planet_mid:
            planet_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(0.06, 0.19, 0.44, 1.0))
            planet_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(0.42, 0.36, 0.24, 1.0))
            planet_mid.set_scalar_parameter_value("SeedOffset", 14.2)
            planet_mid.set_scalar_parameter_value("CraterStrength", 0.18)
            planet_mid.set_scalar_parameter_value("OceanLevel", 0.49)
            planet_mid.set_scalar_parameter_value("VolcanicEmission", 0.0)
        spawned.append(
            _spawn_transient_mesh(
                sphere, planet_mid or m_planet, planet_loc, unreal.Rotator(12.0, 0.0, 20.0), unreal.Vector(11.0, 11.0, 11.0), "Preview_HeroPlanet"
            )
        )

        sun_dir_vec = unreal.Vector(
            star_loc.x - planet_loc.x,
            star_loc.y - planet_loc.y,
            star_loc.z - planet_loc.z,
        )
        sd_len = max(math.sqrt(sun_dir_vec.x ** 2 + sun_dir_vec.y ** 2 + sun_dir_vec.z ** 2), 1e-4)
        atmo_mid = _create_mid(world, m_atmo)
        if atmo_mid:
            atmo_mid.set_vector_parameter_value(
                "SunDir",
                unreal.LinearColor(sun_dir_vec.x / sd_len, sun_dir_vec.y / sd_len, sun_dir_vec.z / sd_len, 1.0),
            )
            atmo_mid.set_vector_parameter_value("RayleighColor", unreal.LinearColor(0.24, 0.58, 1.0, 1.0))
            atmo_mid.set_scalar_parameter_value("OpticalDepth", 1.8)
            atmo_mid.set_scalar_parameter_value("MieFactor", 0.55)
            atmo_mid.set_scalar_parameter_value("Intensity", 2.8)
        spawned.append(
            _spawn_transient_mesh(
                sphere, atmo_mid or m_atmo, planet_loc, unreal.Rotator(0, 0, 0), unreal.Vector(11.55, 11.55, 11.55), "Preview_HeroAtmosphere"
            )
        )

        ring_mid = _create_mid(world, m_ring)
        if ring_mid:
            ring_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.86, 0.79, 0.68, 1.0))
            ring_mid.set_scalar_parameter_value("InnerRadiusRatio", 0.46)
            ring_mid.set_scalar_parameter_value("OuterRadiusRatio", 0.98)
            ring_mid.set_scalar_parameter_value("OpticalDepth", 0.85)
            ring_mid.set_scalar_parameter_value("SeedOffset", 4.7)
        # Use BasicShapes/Plane (planar [0..1] UV) for a seamless 360-degree planetary ring disc.
        spawned.append(
            _spawn_transient_mesh(
                plane, ring_mid or m_ring, planet_loc, unreal.Rotator(22.0, -14.0, 0.0), unreal.Vector(27.0, 27.0, 1.0), "Preview_HeroRing"
            )
        )

        # 4. Volcanic Inner World (magma fissure night-side emission)
        volc_loc = unreal.Vector(1450.0, 1350.0, -420.0)
        volc_mid = _create_mid(world, m_planet)
        if volc_mid:
            volc_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(0.11, 0.08, 0.07, 1.0))
            volc_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(0.24, 0.16, 0.13, 1.0))
            volc_mid.set_scalar_parameter_value("SeedOffset", 31.4)
            volc_mid.set_scalar_parameter_value("CraterStrength", 0.42)
            volc_mid.set_scalar_parameter_value("OceanLevel", 0.35)
            volc_mid.set_scalar_parameter_value("VolcanicEmission", 2.2)
        spawned.append(
            _spawn_transient_mesh(
                sphere, volc_mid or m_planet, volc_loc, unreal.Rotator(0, 0, 0), unreal.Vector(5.2, 5.2, 5.2), "Preview_VolcanicPlanet"
            )
        )

        # 5. Gravitational Anomaly / Black Hole Accretion Disk showcase
        bh_loc = unreal.Vector(2600.0, 2100.0, 860.0)
        cam_loc_overview = unreal.Vector(-2500.0, -900.0, 680.0)
        to_cam = unreal.Vector(
            cam_loc_overview.x - bh_loc.x,
            cam_loc_overview.y - bh_loc.y,
            cam_loc_overview.z - bh_loc.z,
        )
        # Plane +Z faces the camera, +Y aligns near world-up (slight cinematic tilt) so accretion disk (+X) is horizontal.
        bh_plane_rot = unreal.MathLibrary.make_rot_from_zy(to_cam, unreal.Vector(0.0, 0.22, 0.975))
        bh_mid = _create_mid(world, m_bh)
        if bh_mid:
            bh_mid.set_scalar_parameter_value("SchwarzschildRadiusUV", 0.085)
            bh_mid.set_scalar_parameter_value("DiskTiltY", 0.28)
            bh_mid.set_scalar_parameter_value("Intensity", 2.4)
        spawned.append(
            _spawn_transient_mesh(
                plane, bh_mid or m_bh, bh_loc, bh_plane_rot, unreal.Vector(22.0, 22.0, 22.0), "Preview_BlackHoleAnomaly"
            )
        )

        # 6. Deterministic Multi-Spectral Instanced Starfield Backdrop (using M_SpacewarStarfield)
        temps = [32000.0, 18000.0, 9200.0, 6800.0, 5778.0, 4400.0, 3200.0]
        star_shell_r = 28000.0
        golden_angle = math.pi * (3.0 - math.sqrt(5.0))
        num_stars = 360

        star_sys_cls = getattr(unreal, "SpacewarStarSystemActor", None)
        if star_sys_cls is not None:
            starfield_actor = _spawn_actor(star_sys_cls, unreal.Vector(0.0, 0.0, 0.0), transient=True)
            starfield_actor.set_actor_label("Preview_InstancedStarfield")
            starfield_actor.primary_star_mesh.set_visibility(False)
            starfield_actor.primary_star_light.set_intensity(0.0)
            ism = starfield_actor.starfield_component
            ism.set_static_mesh(sphere)
            ism.set_cast_shadow(False)
            if m_starfield is not None:
                ism.set_material(0, m_starfield)
            for i in range(num_stars):
                y_n = 1.0 - (2.0 * (i + 0.5) / num_stars)
                rad_xz = math.sqrt(max(0.0, 1.0 - y_n * y_n))
                theta = golden_angle * i
                sx = math.cos(theta) * rad_xz * star_shell_r
                sy = math.sin(theta) * rad_xz * star_shell_r
                sz = y_n * star_shell_r
                scale_s = 0.55 + ((i * 37) % 100) / 100.0 * 1.45
                idx = ism.add_instance(
                    unreal.Transform(
                        unreal.Vector(sx, sy, sz),
                        unreal.Rotator(0.0, 0.0, 0.0),
                        unreal.Vector(scale_s, scale_s, scale_s),
                    ),
                    True,
                )
                r_c, g_c, b_c = _kelvin_to_linear_rgb_py(temps[(i * 5) % len(temps)])
                rel_mag = 0.55 + ((i * 19) % 100) / 100.0 * 1.75
                ism.set_custom_data_value(idx, 0, float(r_c), False)
                ism.set_custom_data_value(idx, 1, float(g_c), False)
                ism.set_custom_data_value(idx, 2, float(b_c), False)
                ism.set_custom_data_value(idx, 3, float(rel_mag), i == num_stars - 1)
            spawned.append(starfield_actor)
        else:
            # Fallback background stars if SpacewarStarSystemActor class is not registered
            for i in range(48):
                y_n = 1.0 - (2.0 * (i + 0.5) / 48)
                rad_xz = math.sqrt(max(0.0, 1.0 - y_n * y_n))
                theta = golden_angle * i
                loc = unreal.Vector(
                    math.cos(theta) * rad_xz * star_shell_r,
                    math.sin(theta) * rad_xz * star_shell_r,
                    y_n * star_shell_r,
                )
                spawned.append(
                    _spawn_transient_mesh(
                        sphere, m_starfield or m_star, loc, unreal.Rotator(0, 0, 0), unreal.Vector(1.0, 1.0, 1.0), f"Preview_BgStar_{i}"
                    )
                )

        # Frame 1: Dorvi-293 orbital overview (star, pulsar, ringed planet + atmosphere, volcanic world, black hole, starfield)
        cam_rot_overview = _look_at_rotator(cam_loc_overview, unreal.Vector(900.0, 200.0, 180.0))
        captured_paths.append(
            capture_scene_to_png(
                world,
                cam_loc_overview,
                cam_rot_overview,
                os.path.join(output_dir, "dorvi293_system_overview.png"),
                width=width,
                height=height,
                fov_deg=58.0,
            )
        )

        # Frame 2: Sunlit terminator orbital flyby of ringed terrestrial planet + Rayleigh/Mie atmospheric rim
        cam_loc_planet = unreal.Vector(1150.0, -1750.0, 560.0)
        cam_rot_planet = _look_at_rotator(cam_loc_planet, unreal.Vector(-40.0, 60.0, 40.0))
        captured_paths.append(
            capture_scene_to_png(
                world,
                cam_loc_planet,
                cam_rot_planet,
                os.path.join(output_dir, "dorvi293_ringed_planet_closeup.png"),
                width=width,
                height=height,
                fov_deg=48.0,
            )
        )

        # Frame 3: Walkable 4-compartment MV Kestrel-7 interior (Engineering Core looking toward Flight Deck)
        interior_cls = getattr(unreal, "SpacewarInteriorActor", None)
        if interior_cls is not None:
            int_origin = unreal.Vector(0.0, 0.0, -25000.0)
            interior_actor = _spawn_actor(interior_cls, int_origin, transient=True)
            interior_actor.set_actor_label("Preview_Kestrel7Interior")
            interior_actor.build_interior_geometry()
            spawned.append(interior_actor)

            cam_loc_int = unreal.Vector(int_origin.x - 235.0, int_origin.y + 115.0, int_origin.z + 158.0)
            cam_rot_int = _look_at_rotator(
                cam_loc_int,
                unreal.Vector(int_origin.x + 260.0, int_origin.y - 10.0, int_origin.z + 130.0),
            )
            captured_paths.append(
                capture_scene_to_png(
                    world,
                    cam_loc_int,
                    cam_rot_int,
                    os.path.join(output_dir, "kestrel7_interior_walkable.png"),
                    width=width,
                    height=height,
                    fov_deg=72.0,
                )
            )
    finally:
        for actor in spawned:
            _destroy_actor(actor)

    return captured_paths


def capture_sprint2_screenshots(output_dir: str, width: int = 1920, height: int = 1080):
    """
    Captures live GPU-rendered 1920x1080 RTX 4050 showcase frames for Sprint 2 (v0.6.0-alpha):
      1. dorvi293_volumetric_nebula.png  — Volumetric ray-marched nebula + Dorvi-293 binary star, ringed planet & starfield
      2. kestrel7_pbr_interior_panels.png — Uncheckered PBR MV Kestrel-7 interior with live 3D diegetic maintenance displays
      3. dorvi293_combat_exchange.png     — Live 3D tactical combat projectile exchange (railgun, pulse laser, torpedo, shields)
    All preview actors are strictly transient and destroyed before returning so L_Dorvi293.umap stays untouched.
    """
    world = _get_editor_world()
    if world is None:
        raise RuntimeError("No active editor UWorld available for Sprint 2 screenshot capture.")

    sphere = EAL.load_asset("/Engine/BasicShapes/Sphere")
    cube = EAL.load_asset("/Engine/BasicShapes/Cube")
    cone = EAL.load_asset("/Engine/BasicShapes/Cone")
    cylinder = EAL.load_asset("/Engine/BasicShapes/Cylinder")
    plane = EAL.load_asset("/Engine/BasicShapes/Plane")

    m_star = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarStar")
    m_planet = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarPlanet")
    m_atmo = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarAtmosphere")
    m_bh = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarBlackHole")
    m_starfield = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarStarfield")
    m_ring = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarRing")
    m_nebula = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarNebula")
    m_hull = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarInteriorHull")
    m_deck = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarInteriorDeck")
    m_emissive = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarInteriorEmissive")
    m_glass = EAL.load_asset(f"{MATERIALS_DIR}/M_SpacewarInteriorGlass")

    for mat_asset in (
        m_star, m_planet, m_atmo, m_bh, m_starfield, m_ring,
        m_nebula, m_hull, m_deck, m_emissive, m_glass,
    ):
        if mat_asset is not None:
            _recompile_material_safe(mat_asset)

    spawned = []
    captured_paths = []
    os.makedirs(os.path.abspath(output_dir), exist_ok=True)

    try:
        # -------------------------------------------------------------------
        # Shared Dorvi-293 + Volumetric Nebula + Starfield backdrop
        # -------------------------------------------------------------------
        star_loc = unreal.Vector(4600.0, -2400.0, 950.0)
        star_mid = _create_mid(world, m_star)
        if star_mid:
            star_mid.set_vector_parameter_value("Color", unreal.LinearColor(1.0, 0.84, 0.56, 1.0))
            star_mid.set_scalar_parameter_value("EmissiveIntensity", 5.0)
        spawned.append(
            _spawn_transient_mesh(
                sphere, star_mid or m_star, star_loc, unreal.Rotator(0, 0, 0), unreal.Vector(14.0, 14.0, 14.0), "S2_Dorvi293A"
            )
        )

        star_light = _spawn_actor(unreal.PointLight, star_loc, transient=True)
        if star_light is not None:
            plc = star_light.point_light_component
            plc.set_mobility(unreal.ComponentMobility.MOVABLE)
            plc.set_editor_property("use_inverse_squared_falloff", False)
            plc.set_editor_property("light_falloff_exponent", 1.15)
            plc.set_intensity(15.0)
            plc.set_attenuation_radius(60000.0)
            plc.set_light_color(unreal.LinearColor(1.0, 0.91, 0.76, 1.0))
            spawned.append(star_light)

        pulsar_loc = unreal.Vector(6600.0, 3100.0, 1650.0)
        pulsar_mid = _create_mid(world, m_star)
        if pulsar_mid:
            pulsar_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.35, 0.82, 1.0, 1.0))
            pulsar_mid.set_scalar_parameter_value("EmissiveIntensity", 6.5)
            pulsar_mid.set_scalar_parameter_value("GranulationScale", 11.0)
        spawned.append(
            _spawn_transient_mesh(
                sphere, pulsar_mid or m_star, pulsar_loc, unreal.Rotator(0, 0, 0), unreal.Vector(4.5, 4.5, 4.5), "S2_Dorvi293B_Pulsar"
            )
        )

        # Layered Volumetric Nebula Pockets (M_SpacewarNebula ray-marched FBM + ionized filaments)
        neb1_loc = unreal.Vector(5400.0, 1800.0, 1200.0)
        neb1_mid = _create_mid(world, m_nebula)
        if neb1_mid:
            neb1_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(0.10, 0.42, 0.84, 1.0))
            neb1_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(0.68, 0.18, 0.36, 1.0))
            neb1_mid.set_vector_parameter_value("FilamentColor", unreal.LinearColor(1.0, 0.64, 0.28, 1.0))
            neb1_mid.set_vector_parameter_value("LightDir", unreal.LinearColor(-0.25, -0.88, -0.10, 1.0))
            neb1_mid.set_scalar_parameter_value("DensityScale", 1.75)
            neb1_mid.set_scalar_parameter_value("AbsorptionCoeff", 1.85)
            neb1_mid.set_scalar_parameter_value("AnisotropyG", 0.58)
            neb1_mid.set_scalar_parameter_value("SeedOffset", 7.3)
            neb1_mid.set_scalar_parameter_value("MaxSteps", 24.0)
            neb1_mid.set_scalar_parameter_value("Intensity", 2.15)
        spawned.append(
            _spawn_transient_mesh(
                sphere, neb1_mid or m_nebula, neb1_loc, unreal.Rotator(14.0, 22.0, -18.0), unreal.Vector(64.0, 48.0, 38.0), "S2_VolumetricNebula_Main"
            )
        )

        neb2_loc = unreal.Vector(3400.0, -3900.0, -850.0)
        neb2_mid = _create_mid(world, m_nebula)
        if neb2_mid:
            neb2_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(0.14, 0.56, 0.68, 1.0))
            neb2_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(0.38, 0.18, 0.66, 1.0))
            neb2_mid.set_vector_parameter_value("FilamentColor", unreal.LinearColor(0.45, 0.92, 1.0, 1.0))
            neb2_mid.set_vector_parameter_value("LightDir", unreal.LinearColor(0.45, 0.62, 0.64, 1.0))
            neb2_mid.set_scalar_parameter_value("DensityScale", 1.45)
            neb2_mid.set_scalar_parameter_value("AbsorptionCoeff", 1.65)
            neb2_mid.set_scalar_parameter_value("AnisotropyG", 0.50)
            neb2_mid.set_scalar_parameter_value("SeedOffset", 19.8)
            neb2_mid.set_scalar_parameter_value("MaxSteps", 20.0)
            neb2_mid.set_scalar_parameter_value("Intensity", 1.85)
        spawned.append(
            _spawn_transient_mesh(
                sphere, neb2_mid or m_nebula, neb2_loc, unreal.Rotator(-10.0, 15.0, 32.0), unreal.Vector(44.0, 34.0, 28.0), "S2_VolumetricNebula_Secondary"
            )
        )

        # Hero Ringed Ocean Planet + Atmosphere + Banded Ring
        planet_loc = unreal.Vector(0.0, 0.0, 0.0)
        planet_mid = _create_mid(world, m_planet)
        if planet_mid:
            planet_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(0.06, 0.19, 0.44, 1.0))
            planet_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(0.42, 0.36, 0.24, 1.0))
            planet_mid.set_scalar_parameter_value("SeedOffset", 14.2)
            planet_mid.set_scalar_parameter_value("CraterStrength", 0.18)
            planet_mid.set_scalar_parameter_value("OceanLevel", 0.49)
            planet_mid.set_scalar_parameter_value("VolcanicEmission", 0.0)
        spawned.append(
            _spawn_transient_mesh(
                sphere, planet_mid or m_planet, planet_loc, unreal.Rotator(12.0, 0.0, 20.0), unreal.Vector(10.5, 10.5, 10.5), "S2_HeroPlanet"
            )
        )

        sd_vec = unreal.Vector(star_loc.x - planet_loc.x, star_loc.y - planet_loc.y, star_loc.z - planet_loc.z)
        sd_len = max(math.sqrt(sd_vec.x ** 2 + sd_vec.y ** 2 + sd_vec.z ** 2), 1e-4)
        atmo_mid = _create_mid(world, m_atmo)
        if atmo_mid:
            atmo_mid.set_vector_parameter_value(
                "SunDir", unreal.LinearColor(sd_vec.x / sd_len, sd_vec.y / sd_len, sd_vec.z / sd_len, 1.0)
            )
            atmo_mid.set_vector_parameter_value("RayleighColor", unreal.LinearColor(0.24, 0.58, 1.0, 1.0))
            atmo_mid.set_scalar_parameter_value("OpticalDepth", 1.8)
            atmo_mid.set_scalar_parameter_value("MieFactor", 0.55)
            atmo_mid.set_scalar_parameter_value("Intensity", 2.8)
        spawned.append(
            _spawn_transient_mesh(
                sphere, atmo_mid or m_atmo, planet_loc, unreal.Rotator(0, 0, 0), unreal.Vector(11.05, 11.05, 11.05), "S2_HeroAtmosphere"
            )
        )

        ring_mid = _create_mid(world, m_ring)
        if ring_mid:
            ring_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.86, 0.79, 0.68, 1.0))
            ring_mid.set_scalar_parameter_value("InnerRadiusRatio", 0.46)
            ring_mid.set_scalar_parameter_value("OuterRadiusRatio", 0.98)
            ring_mid.set_scalar_parameter_value("OpticalDepth", 0.85)
            ring_mid.set_scalar_parameter_value("SeedOffset", 4.7)
        spawned.append(
            _spawn_transient_mesh(
                plane, ring_mid or m_ring, planet_loc, unreal.Rotator(22.0, -14.0, 0.0), unreal.Vector(25.5, 25.5, 1.0), "S2_HeroRing"
            )
        )

        # Black Hole Gravitational Anomaly
        cam_loc_neb = unreal.Vector(-2650.0, -950.0, 720.0)
        bh_loc = unreal.Vector(2400.0, 2250.0, 960.0)
        to_cam = unreal.Vector(cam_loc_neb.x - bh_loc.x, cam_loc_neb.y - bh_loc.y, cam_loc_neb.z - bh_loc.z)
        bh_rot = unreal.MathLibrary.make_rot_from_zy(to_cam, unreal.Vector(0.0, 0.22, 0.975))
        bh_mid = _create_mid(world, m_bh)
        if bh_mid:
            bh_mid.set_scalar_parameter_value("SchwarzschildRadiusUV", 0.085)
            bh_mid.set_scalar_parameter_value("DiskTiltY", 0.28)
            bh_mid.set_scalar_parameter_value("Intensity", 2.4)
        spawned.append(
            _spawn_transient_mesh(
                plane, bh_mid or m_bh, bh_loc, bh_rot, unreal.Vector(20.0, 20.0, 20.0), "S2_BlackHoleAnomaly"
            )
        )

        # Multi-Spectral Instanced Starfield Backdrop
        temps = [32000.0, 18000.0, 9200.0, 6800.0, 5778.0, 4400.0, 3200.0]
        star_shell_r = 28000.0
        golden_angle = math.pi * (3.0 - math.sqrt(5.0))
        num_stars = 360
        star_sys_cls = getattr(unreal, "SpacewarStarSystemActor", None)
        if star_sys_cls is not None:
            starfield_actor = _spawn_actor(star_sys_cls, unreal.Vector(0.0, 0.0, 0.0), transient=True)
            starfield_actor.set_actor_label("S2_InstancedStarfield")
            starfield_actor.primary_star_mesh.set_visibility(False)
            starfield_actor.primary_star_light.set_intensity(0.0)
            ism = starfield_actor.starfield_component
            ism.set_static_mesh(sphere)
            ism.set_cast_shadow(False)
            if m_starfield is not None:
                ism.set_material(0, m_starfield)
            for i in range(num_stars):
                y_n = 1.0 - (2.0 * (i + 0.5) / num_stars)
                rad_xz = math.sqrt(max(0.0, 1.0 - y_n * y_n))
                theta = golden_angle * i
                sx = math.cos(theta) * rad_xz * star_shell_r
                sy = math.sin(theta) * rad_xz * star_shell_r
                sz = y_n * star_shell_r
                scale_s = 0.55 + ((i * 37) % 100) / 100.0 * 1.45
                idx = ism.add_instance(
                    unreal.Transform(
                        unreal.Vector(sx, sy, sz),
                        unreal.Rotator(0.0, 0.0, 0.0),
                        unreal.Vector(scale_s, scale_s, scale_s),
                    ),
                    True,
                )
                r_c, g_c, b_c = _kelvin_to_linear_rgb_py(temps[(i * 5) % len(temps)])
                rel_mag = 0.55 + ((i * 19) % 100) / 100.0 * 1.75
                ism.set_custom_data_value(idx, 0, float(r_c), False)
                ism.set_custom_data_value(idx, 1, float(g_c), False)
                ism.set_custom_data_value(idx, 2, float(b_c), False)
                ism.set_custom_data_value(idx, 3, float(rel_mag), i == num_stars - 1)
            spawned.append(starfield_actor)

        # Frame 1: Volumetric Nebula + Dorvi-293 orbital vista
        cam_rot_neb = _look_at_rotator(cam_loc_neb, unreal.Vector(1350.0, 350.0, 340.0))
        captured_paths.append(
            capture_scene_to_png(
                world,
                cam_loc_neb,
                cam_rot_neb,
                os.path.join(output_dir, "dorvi293_volumetric_nebula.png"),
                width=width,
                height=height,
                fov_deg=60.0,
            )
        )

        # -------------------------------------------------------------------
        # Frame 2: Upgraded PBR MV Kestrel-7 Interior + Live 3D Maintenance Panels
        # -------------------------------------------------------------------
        interior_cls = getattr(unreal, "SpacewarInteriorActor", None)
        if interior_cls is not None:
            int_origin = unreal.Vector(0.0, 0.0, -25000.0)
            interior_actor = _spawn_actor(interior_cls, int_origin, transient=True)
            interior_actor.set_actor_label("S2_Kestrel7PBRInterior")

            ship_cls = getattr(unreal, "SpacewarShipPawn", None)
            if ship_cls is not None:
                ship_ref = _spawn_actor(ship_cls, unreal.Vector(0.0, 0.0, -32000.0), transient=True)
                if ship_ref is not None:
                    spawned.append(ship_ref)
                    if hasattr(interior_actor, "bind_ship_components"):
                        interior_actor.bind_ship_components(
                            ship_ref.interior_component,
                            ship_ref.ship_systems_component,
                        )

            interior_actor.build_interior_geometry()
            if hasattr(interior_actor, "update_lighting_from_ship_systems"):
                interior_actor.update_lighting_from_ship_systems(0.016)
            if hasattr(interior_actor, "update_station_status_visuals"):
                interior_actor.update_station_status_visuals()
            spawned.append(interior_actor)

            cam_loc_int = unreal.Vector(int_origin.x - 235.0, int_origin.y + 112.0, int_origin.z + 156.0)
            cam_rot_int = _look_at_rotator(
                cam_loc_int,
                unreal.Vector(int_origin.x + 250.0, int_origin.y - 10.0, int_origin.z + 128.0),
            )
            captured_paths.append(
                capture_scene_to_png(
                    world,
                    cam_loc_int,
                    cam_rot_int,
                    os.path.join(output_dir, "kestrel7_pbr_interior_panels.png"),
                    width=width,
                    height=height,
                    fov_deg=72.0,
                )
            )

        # -------------------------------------------------------------------
        # Frame 3: Live 3D Tactical Combat Projectile Exchange
        # -------------------------------------------------------------------
        combat_spawned = []
        try:
            kestrel_loc = unreal.Vector(-1850.0, -680.0, 420.0)
            raider_loc = unreal.Vector(-420.0, 320.0, 620.0)
            combat_dir = unreal.Vector(
                raider_loc.x - kestrel_loc.x,
                raider_loc.y - kestrel_loc.y,
                raider_loc.z - kestrel_loc.z,
            )
            kestrel_rot = _look_at_rotator(kestrel_loc, raider_loc)
            raider_rot = _look_at_rotator(raider_loc, kestrel_loc)

            # MV Kestrel-7 hull (ceramic-titanium PBR + canopy glass + teal Helion thrusters)
            kestrel_hull_mid = _create_mid(world, m_hull)
            if kestrel_hull_mid:
                kestrel_hull_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.32, 0.36, 0.42, 1.0))
                kestrel_hull_mid.set_scalar_parameter_value("Metallic", 0.42)
                kestrel_hull_mid.set_scalar_parameter_value("Roughness", 0.42)
            # Cone points +Z by default; tilt -90 pitch so nose points along forward +X
            kestrel_cone_rot = unreal.Rotator(kestrel_rot.roll, kestrel_rot.pitch - 90.0, kestrel_rot.yaw)
            combat_spawned.append(
                _spawn_transient_mesh(
                    cone, kestrel_hull_mid or m_hull, kestrel_loc, kestrel_cone_rot, unreal.Vector(2.2, 1.4, 3.6), "S2_Combat_KestrelHull"
                )
            )
            thruster_teal = _create_mid(world, m_emissive)
            if thruster_teal:
                thruster_teal.set_vector_parameter_value("Color", unreal.LinearColor(0.18, 0.90, 0.85, 1.0))
                thruster_teal.set_scalar_parameter_value("EmissiveIntensity", 8.0)
            kestrel_aft = unreal.Vector(
                kestrel_loc.x - combat_dir.x * 0.11,
                kestrel_loc.y - combat_dir.y * 0.11,
                kestrel_loc.z - combat_dir.z * 0.11,
            )
            combat_spawned.append(
                _spawn_transient_mesh(
                    sphere, thruster_teal or m_emissive, kestrel_aft, unreal.Rotator(0, 0, 0), unreal.Vector(0.95, 0.95, 0.95), "S2_Combat_KestrelDrive"
                )
            )

            # Hostile Vespera Raider-4 + shield shimmer shell
            raider_cls = getattr(unreal, "SpacewarEnemyShipActor", None)
            if raider_cls is not None:
                raider_actor = _spawn_actor(raider_cls, raider_loc, raider_rot, transient=True)
                if raider_actor is not None:
                    raider_actor.set_actor_label("S2_Combat_VesperaRaider")
                    combat_spawned.append(raider_actor)
            else:
                raider_hull_mid = _create_mid(world, m_hull)
                if raider_hull_mid:
                    raider_hull_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.32, 0.11, 0.11, 1.0))
                raider_cone_rot = unreal.Rotator(raider_rot.roll, raider_rot.pitch - 90.0, raider_rot.yaw)
                combat_spawned.append(
                    _spawn_transient_mesh(
                        cone, raider_hull_mid or m_hull, raider_loc, raider_cone_rot, unreal.Vector(2.4, 1.8, 3.4), "S2_Combat_RaiderHull"
                    )
                )

            # Raider shield impact shell (glowing directional amber-cyan deflector hit)
            shield_mid = _create_mid(world, m_atmo)
            if shield_mid:
                cd_len = max(math.sqrt(combat_dir.x ** 2 + combat_dir.y ** 2 + combat_dir.z ** 2), 1e-4)
                shield_mid.set_vector_parameter_value(
                    "SunDir",
                    unreal.LinearColor(-combat_dir.x / cd_len, -combat_dir.y / cd_len, -combat_dir.z / cd_len, 1.0),
                )
                shield_mid.set_vector_parameter_value("RayleighColor", unreal.LinearColor(0.95, 0.55, 0.22, 1.0))
                shield_mid.set_scalar_parameter_value("OpticalDepth", 2.4)
                shield_mid.set_scalar_parameter_value("MieFactor", 0.9)
                shield_mid.set_scalar_parameter_value("Intensity", 4.5)
            combat_spawned.append(
                _spawn_transient_mesh(
                    sphere, shield_mid or m_atmo, raider_loc, unreal.Rotator(0, 0, 0), unreal.Vector(4.4, 4.4, 4.4), "S2_Combat_RaiderShieldHit"
                )
            )

            # 3D Combat Projectiles in flight: Railgun amber slug, Pulse Laser cyan bolt, Guided Torpedo
            amber_slug_mid = _create_mid(world, m_emissive)
            if amber_slug_mid:
                amber_slug_mid.set_vector_parameter_value("Color", unreal.LinearColor(1.0, 0.68, 0.16, 1.0))
                amber_slug_mid.set_scalar_parameter_value("EmissiveIntensity", 14.0)
            cyan_bolt_mid = _create_mid(world, m_emissive)
            if cyan_bolt_mid:
                cyan_bolt_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.28, 0.95, 1.0, 1.0))
                cyan_bolt_mid.set_scalar_parameter_value("EmissiveIntensity", 16.0)
            red_salvo_mid = _create_mid(world, m_emissive)
            if red_salvo_mid:
                red_salvo_mid.set_vector_parameter_value("Color", unreal.LinearColor(1.0, 0.22, 0.12, 1.0))
                red_salvo_mid.set_scalar_parameter_value("EmissiveIntensity", 14.0)

            bolt_rot = unreal.Rotator(kestrel_rot.roll, kestrel_rot.pitch - 90.0, kestrel_rot.yaw)

            def _lerp_vec(a, b, t, off=(0.0, 0.0, 0.0)):
                return unreal.Vector(
                    a.x + (b.x - a.x) * t + off[0],
                    a.y + (b.y - a.y) * t + off[1],
                    a.z + (b.z - a.z) * t + off[2],
                )

            # Outbound Kestrel-7 kinetic railgun slugs (amber)
            for idx, frac_t in enumerate((0.28, 0.56, 0.84)):
                combat_spawned.append(
                    _spawn_transient_mesh(
                        cylinder,
                        amber_slug_mid or m_emissive,
                        _lerp_vec(kestrel_loc, raider_loc, frac_t, (0.0, -18.0, 12.0)),
                        bolt_rot,
                        unreal.Vector(0.14, 0.14, 2.2),
                        f"S2_Combat_RailgunSlug_{idx}",
                    )
                )

            # Outbound Kestrel-7 pulse laser beam bolt (cyan-white)
            combat_spawned.append(
                _spawn_transient_mesh(
                    cylinder,
                    cyan_bolt_mid or m_emissive,
                    _lerp_vec(kestrel_loc, raider_loc, 0.44, (0.0, 26.0, -14.0)),
                    bolt_rot,
                    unreal.Vector(0.10, 0.10, 4.4),
                    "S2_Combat_PulseLaserBolt",
                )
            )

            # Outbound Guided Torpedo curving high-arc toward raider
            torp_loc = _lerp_vec(kestrel_loc, raider_loc, 0.66, (0.0, 95.0, 115.0))
            combat_spawned.append(
                _spawn_transient_mesh(
                    sphere,
                    star_mid or m_star,
                    torp_loc,
                    unreal.Rotator(0, 0, 0),
                    unreal.Vector(0.42, 0.42, 0.42),
                    "S2_Combat_GuidedTorpedo",
                )
            )

            # Inbound Vespera Raider crimson return salvo
            for idx, frac_t in enumerate((0.24, 0.62)):
                combat_spawned.append(
                    _spawn_transient_mesh(
                        cylinder,
                        red_salvo_mid or m_emissive,
                        _lerp_vec(raider_loc, kestrel_loc, frac_t, (0.0, -64.0, -34.0)),
                        bolt_rot,
                        unreal.Vector(0.13, 0.13, 2.6),
                        f"S2_Combat_RaiderSalvo_{idx}",
                    )
                )

            # Local combat fill light so hull ceramic panels read cleanly against deep space
            combat_light = _spawn_actor(unreal.PointLight, unreal.Vector(-1200.0, -180.0, 720.0), transient=True)
            if combat_light is not None:
                cplc = combat_light.point_light_component
                cplc.set_mobility(unreal.ComponentMobility.MOVABLE)
                cplc.set_editor_property("use_inverse_squared_falloff", False)
                cplc.set_intensity(6.5)
                cplc.set_attenuation_radius(6000.0)
                cplc.set_light_color(unreal.LinearColor(1.0, 0.78, 0.55, 1.0))
                combat_spawned.append(combat_light)

            cam_loc_combat = unreal.Vector(-2380.0, -1080.0, 640.0)
            cam_rot_combat = _look_at_rotator(cam_loc_combat, unreal.Vector(-620.0, 120.0, 560.0))
            captured_paths.append(
                capture_scene_to_png(
                    world,
                    cam_loc_combat,
                    cam_rot_combat,
                    os.path.join(output_dir, "dorvi293_combat_exchange.png"),
                    width=width,
                    height=height,
                    fov_deg=54.0,
                )
            )
        finally:
            for c_actor in combat_spawned:
                _destroy_actor(c_actor)
    finally:
        for actor in spawned:
            _destroy_actor(actor)

    return captured_paths


# ---------------------------------------------------------------------------
# CLI Entry Point
# ---------------------------------------------------------------------------

def _parse_args(argv):
    parser = argparse.ArgumentParser(description="Generate SPACEWAR UE 5.9 materials, L_Dorvi293 map, and screenshots.")
    parser.add_argument("--skip-materials", action="store_true", help="Do not generate/rebuild materials.")
    parser.add_argument("--skip-map", action="store_true", help="Do not regenerate /Game/Spacewar/Maps/L_Dorvi293.")
    parser.add_argument("--capture-dir", default=os.environ.get("SPACEWAR_CAPTURE_DIR", ""), help="Output dir for RTX 4050 PNG captures.")
    parser.add_argument(
        "--capture-mode",
        choices=("sprint2", "sprint1", "all"),
        default=os.environ.get("SPACEWAR_CAPTURE_MODE", "sprint2"),
        help="Which RTX 4050 showcase capture suite to execute when --capture-dir is set (default: sprint2).",
    )
    parser.add_argument(
        "--capture-only",
        action="store_true",
        default=os.environ.get("SPACEWAR_CAPTURE_ONLY", "0") in ("1", "true", "True"),
        help="Skip authoring and only capture rendered frames.",
    )
    parser.add_argument("--res", default=os.environ.get("SPACEWAR_CAPTURE_RES", "1920x1080"), help="Capture resolution WxH.")
    # Ignore any Unreal Engine command-line flags forwarded into sys.argv.
    known, _unknown = parser.parse_known_args(argv)
    return known


def main(argv=None) -> int:
    args = _parse_args(sys.argv[1:] if argv is None else argv)

    if not args.capture_only:
        if not args.skip_materials:
            generate_all_materials()
        if not args.skip_map:
            generate_dorvi293_map()
        save_spacewar_assets()

    if args.capture_dir:
        try:
            w_str, h_str = args.res.lower().split("x", 1)
            width, height = int(w_str), int(h_str)
        except Exception:
            width, height = 1920, 1080
        if args.capture_only and EAL.does_asset_exist(DORVI293_MAP_PATH):
            level_sub = _get_level_editor_subsystem()
            if level_sub is not None:
                level_sub.load_level(DORVI293_MAP_PATH)
            else:
                unreal.EditorLevelLibrary.load_level(DORVI293_MAP_PATH)
        paths = []
        if args.capture_mode in ("sprint1", "all"):
            paths.extend(capture_dorvi293_screenshots(args.capture_dir, width=width, height=height))
        if args.capture_mode in ("sprint2", "all"):
            paths.extend(capture_sprint2_screenshots(args.capture_dir, width=width, height=height))
        for p in paths:
            _log(f"SCREENSHOT_READY: {p}")

    _log("SPACEWAR UE 5.9 asset generation script finished cleanly.")
    return 0


if __name__ == "__main__":
    main()
