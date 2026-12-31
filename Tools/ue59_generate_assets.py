# Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
"""
UE 5.9 Python Editor Asset & Map Generator for SPACEWAR (Dorvi-293).

Creates and compiles real UE 5.9 DX12/SM6 procedural Material assets in
/Game/Spacewar/Materials/ backed by the project's /Project/SPACEWAR/Private/*.usf
HLSL libraries (with automatic clean procedural fallbacks if shader compilation
reports errors), authors the 5 Enhanced Input assets under /Game/Spacewar/Input/
(IA_MoveThrottle, IA_LookTorque, IA_ToggleCamera, IA_ToggleAssist, IMC_Flight),
authors the dark deep-space playable star-system map /Game/Spacewar/Maps/L_Dorvi293,
saves all packages under /Game/Spacewar, and provides GPU-rendered screenshot /
high-res capture helpers for live RTX 4050 frame verification.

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
import json
import math
import os
import struct
import sys
import time
import zlib

import unreal

MATERIALS_DIR = "/Game/Spacewar/Materials"
TEXTURES_DIR = "/Game/Spacewar/Textures"
AUDIO_DIR = "/Game/Spacewar/Audio"
INPUT_DIR = "/Game/Spacewar/Input"
MAPS_DIR = "/Game/Spacewar/Maps"
DORVI293_MAP_PATH = f"{MAPS_DIR}/L_Dorvi293"
ATMO_LUT_ASSET_NAME = "T_SpacewarAtmoTransmittanceLUT"
ATMO_LUT_ASSET_PATH = f"{TEXTURES_DIR}/{ATMO_LUT_ASSET_NAME}"
METASOUND_HUM_ASSET_NAME = "MS_Kestrel7_HullHum"
METASOUND_HUM_ASSET_PATH = f"{AUDIO_DIR}/{METASOUND_HUM_ASSET_NAME}"

IA_MOVE_THROTTLE_PATH = f"{INPUT_DIR}/IA_MoveThrottle"
IA_LOOK_TORQUE_PATH = f"{INPUT_DIR}/IA_LookTorque"
IA_TOGGLE_CAMERA_PATH = f"{INPUT_DIR}/IA_ToggleCamera"
IA_TOGGLE_ASSIST_PATH = f"{INPUT_DIR}/IA_ToggleAssist"
IMC_FLIGHT_PATH = f"{INPUT_DIR}/IMC_Flight"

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
# Precomputed Bruneton-Neyret Transmittance LUT (256x64 Linear RGBA8)
# ---------------------------------------------------------------------------

def _write_rgba_png(filepath: str, width: int, height: int, rgba_bytes: bytes) -> None:
    """Writes a standard uncompressed-filtered RGBA8 PNG using only Python stdlib."""
    def _chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    raw_rows = bytearray()
    stride = width * 4
    for y in range(height):
        raw_rows.append(0)  # Filter type 0 (None)
        raw_rows.extend(rgba_bytes[y * stride : (y + 1) * stride])

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw_rows), level=6)
    png_data = (
        b"\x89PNG\r\n\x1a\n"
        + _chunk(b"IHDR", ihdr)
        + _chunk(b"IDAT", idat)
        + _chunk(b"IEND", b"")
    )
    os.makedirs(os.path.dirname(os.path.abspath(filepath)), exist_ok=True)
    with open(filepath, "wb") as fh:
        fh.write(png_data)


def _compute_bruneton_transmittance_lut_bytes(width: int = 256, height: int = 64) -> bytes:
    """
    Numerically integrates Bruneton-Neyret atmospheric optical depth along rays from
    altitude r at solar zenith cosine mu_s to the top of atmosphere:
      - Rayleigh scattering: beta_R = (5.802e-3, 13.558e-3, 33.1e-3) km^-1, H_R = 8.0 km
      - Mie extinction:      beta_M = 4.44e-3 km^-1, H_M = 1.2 km
      - Ozone absorption:    beta_O = (0.65e-3, 1.881e-3, 0.085e-3) km^-1, tent around 25 km
    UV mapping matches SW_ComputeTransmittanceLutUV in Shaders/Private/AtmosphericScattering.usf:
      - u in [0, 1] -> mu_s = -0.25 + 1.25 * u^2
      - v in [0, 1] -> h_norm = v^2, r = R_bottom + h_norm * (R_top - R_bottom)
    """
    r_bottom = 6360.0
    r_top = 6420.0
    atmo_h = r_top - r_bottom
    h_r = 8.0
    h_m = 1.2
    beta_r = (5.802e-3, 13.558e-3, 33.1e-3)
    beta_m = 4.44e-3
    beta_o = (0.65e-3, 1.881e-3, 0.085e-3)
    steps = 48

    out = bytearray(width * height * 4)
    idx = 0
    for y in range(height):
        v = (y + 0.5) / float(height)
        h_norm = v * v
        r = r_bottom + h_norm * atmo_h

        for x in range(width):
            u = (x + 0.5) / float(width)
            mu = -0.25 + 1.25 * (u * u)

            # Distance to top of atmosphere along ray (r, mu)
            disc_top = max(0.0, r * r * (mu * mu - 1.0) + r_top * r_top)
            d_top = max(0.0, -r * mu + math.sqrt(disc_top))

            # Check planet limb occlusion for rays pointing below horizon
            disc_ground = r * r * (mu * mu - 1.0) + r_bottom * r_bottom
            hits_ground = (mu < 0.0) and (disc_ground > 0.0)

            if hits_ground or d_top <= 1e-4:
                # Smooth horizon twilight attenuation rather than hard binary step
                penumbra = max(0.0, min(1.0, (mu + 0.25) / 0.20))
                tr = math.exp(-6.0 * (1.0 - penumbra)) * 0.14 * penumbra
                tg = math.exp(-9.0 * (1.0 - penumbra)) * 0.05 * penumbra
                tb = math.exp(-14.0 * (1.0 - penumbra)) * 0.015 * penumbra
                alpha = 0.0
            else:
                ds = d_top / float(steps)
                tau_r = 0.0
                tau_m = 0.0
                tau_o = 0.0
                for s_i in range(steps):
                    d = (s_i + 0.5) * ds
                    r_sample = math.sqrt(max(r_bottom * r_bottom, r * r + d * d + 2.0 * r * mu * d))
                    alt = max(0.0, r_sample - r_bottom)
                    tau_r += math.exp(-alt / h_r) * ds
                    tau_m += math.exp(-alt / h_m) * ds
                    ozone_dens = max(0.0, 1.0 - abs(alt - 25.0) / 15.0)
                    tau_o += ozone_dens * ds

                ext_r = beta_r[0] * tau_r + beta_m * tau_m + beta_o[0] * tau_o
                ext_g = beta_r[1] * tau_r + beta_m * tau_m + beta_o[1] * tau_o
                ext_b = beta_r[2] * tau_r + beta_m * tau_m + beta_o[2] * tau_o

                tr = math.exp(-ext_r)
                tg = math.exp(-ext_g)
                tb = math.exp(-ext_b)
                alpha = max(0.0, min(1.0, 1.0 - math.exp(-(tau_r / 80.0))))

            out[idx] = max(0, min(255, int(round(tr * 255.0))))
            out[idx + 1] = max(0, min(255, int(round(tg * 255.0))))
            out[idx + 2] = max(0, min(255, int(round(tb * 255.0))))
            out[idx + 3] = max(0, min(255, int(round(alpha * 255.0))))
            idx += 4

    return bytes(out)


def generate_bruneton_transmittance_lut():
    """
    Generates and imports the 256x64 precomputed Bruneton-Neyret Transmittance LUT
    as /Game/Spacewar/Textures/T_SpacewarAtmoTransmittanceLUT (linear, clamped, no mips).
    """
    if not EAL.does_directory_exist(TEXTURES_DIR):
        EAL.make_directory(TEXTURES_DIR)

    _log(f"Integrating 256x64 Bruneton-Neyret Transmittance LUT -> {ATMO_LUT_ASSET_PATH}...")
    rgba_bytes = _compute_bruneton_transmittance_lut_bytes(256, 64)

    project_saved_dir = unreal.Paths.project_saved_dir()
    temp_png = os.path.abspath(os.path.join(project_saved_dir, "Temp", f"{ATMO_LUT_ASSET_NAME}.png"))
    _write_rgba_png(temp_png, 256, 64, rgba_bytes)

    import_task = unreal.AssetImportTask()
    import_task.set_editor_property("filename", temp_png)
    import_task.set_editor_property("destination_path", TEXTURES_DIR)
    import_task.set_editor_property("destination_name", ATMO_LUT_ASSET_NAME)
    import_task.set_editor_property("replace_existing", True)
    import_task.set_editor_property("replace_existing_settings", True)
    import_task.set_editor_property("automated", True)
    import_task.set_editor_property("save", False)

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([import_task])

    tex = EAL.load_asset(ATMO_LUT_ASSET_PATH)
    if tex is None:
        raise RuntimeError(f"Failed to import Bruneton Transmittance LUT texture at {ATMO_LUT_ASSET_PATH}")

    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_BILINEAR)
    if hasattr(tex, "post_edit_change"):
        tex.post_edit_change()
    EAL.save_loaded_asset(tex, False)

    try:
        os.remove(temp_png)
    except OSError:
        pass

    _log(f"Authored linear 256x64 Bruneton-Neyret Transmittance LUT: {tex.get_path_name()}")
    return tex


# ---------------------------------------------------------------------------
# MetaSounds Asset Generation (/Game/Spacewar/Audio/MS_Kestrel7_HullHum)
# ---------------------------------------------------------------------------

def generate_metasound_assets():
    """
    Authors /Game/Spacewar/Audio/MS_Kestrel7_HullHum using UE 5.9's native
    MetaSoundBuilderSubsystem + MetaSoundEditorSubsystem Python bindings when present.
    Logs clearly if Python MetaSound builder bindings are unavailable (never crashes).
    """
    if not (hasattr(unreal, "MetaSoundBuilderSubsystem") and hasattr(unreal, "MetaSoundEditorSubsystem")):
        _warn("UE 5.9 Python MetaSoundBuilderSubsystem/MetaSoundEditorSubsystem not exposed; skipping MS_Kestrel7_HullHum.")
        return None

    try:
        builder_sub = unreal.get_engine_subsystem(unreal.MetaSoundBuilderSubsystem)
        editor_sub = unreal.get_editor_subsystem(unreal.MetaSoundEditorSubsystem)
        if builder_sub is None or editor_sub is None:
            _warn("MetaSound subsystems returned None; skipping MS_Kestrel7_HullHum.")
            return None

        if not EAL.does_directory_exist(AUDIO_DIR):
            EAL.make_directory(AUDIO_DIR)

        if EAL.does_asset_exist(METASOUND_HUM_ASSET_PATH):
            EAL.delete_asset(METASOUND_HUM_ASSET_PATH)

        builder, _on_play_out, _on_finished_in, audio_out_inputs, res = builder_sub.create_source_builder(
            "MS_Kestrel7_HullHum_Builder",
            unreal.MetaSoundOutputAudioFormat.MONO,
            False,
        )
        if builder is None or res != unreal.MetaSoundBuilderResult.SUCCEEDED or not audio_out_inputs:
            _warn(f"MetaSound CreateSourceBuilder did not succeed (res={res}); skipping MS_Kestrel7_HullHum.")
            return None

        # Expose live float parameters driven by USpacewarAudioComponent::UpdateMetaSoundParameters()
        lit_f1, float_type = builder_sub.create_float_meta_sound_literal(52.0)
        lit_f2, _ = builder_sub.create_float_meta_sound_literal(104.0)
        lit_g1, _ = builder_sub.create_float_meta_sound_literal(0.32)
        lit_g2, _ = builder_sub.create_float_meta_sound_literal(0.14)

        in_freq1, _ = builder.add_graph_input_node("HullHumFrequency", float_type, lit_f1, False)
        in_freq2, _ = builder.add_graph_input_node("HarmonicFrequency", float_type, lit_f2, False)
        in_gain1, _ = builder.add_graph_input_node("HullHumGain", float_type, lit_g1, False)
        in_gain2, _ = builder.add_graph_input_node("HarmonicGain", float_type, lit_g2, False)

        sine_class = unreal.MetasoundFrontendClassName(namespace="UE", name="Sine", variant="Audio")
        sine1, res_s1 = builder.add_node_by_class_name(sine_class, 1)
        sine2, res_s2 = builder.add_node_by_class_name(sine_class, 1)

        if res_s1 == unreal.MetaSoundBuilderResult.SUCCEEDED:
            sine1_freq_in, _ = builder.find_node_input_by_name(sine1, "Frequency")
            sine1_audio_out, _ = builder.find_node_output_by_name(sine1, "Audio")
            builder.connect_nodes(in_freq1, sine1_freq_in)

            mixer_class = unreal.MetasoundFrontendClassName(
                namespace="AudioMixer", name="Audio Mixer (Mono, 2)", variant=""
            )
            mixer, res_mix = builder.add_node_by_class_name(mixer_class, 1)

            if res_mix == unreal.MetaSoundBuilderResult.SUCCEEDED and res_s2 == unreal.MetaSoundBuilderResult.SUCCEEDED:
                sine2_freq_in, _ = builder.find_node_input_by_name(sine2, "Frequency")
                sine2_audio_out, _ = builder.find_node_output_by_name(sine2, "Audio")
                builder.connect_nodes(in_freq2, sine2_freq_in)

                mix_in0, _ = builder.find_node_input_by_name(mixer, "In 0")
                mix_in1, _ = builder.find_node_input_by_name(mixer, "In 1")
                mix_g0, res_g0 = builder.find_node_input_by_name(mixer, "Gain 0")
                mix_g1, res_g1 = builder.find_node_input_by_name(mixer, "Gain 1")
                mix_out, _ = builder.find_node_output_by_name(mixer, "Out")

                builder.connect_nodes(sine1_audio_out, mix_in0)
                builder.connect_nodes(sine2_audio_out, mix_in1)
                if res_g0 == unreal.MetaSoundBuilderResult.SUCCEEDED:
                    builder.connect_nodes(in_gain1, mix_g0)
                if res_g1 == unreal.MetaSoundBuilderResult.SUCCEEDED:
                    builder.connect_nodes(in_gain2, mix_g1)
                builder.connect_nodes(mix_out, audio_out_inputs[0])
            else:
                builder.connect_nodes(sine1_audio_out, audio_out_inputs[0])

        ms_asset, build_res = editor_sub.build_to_asset(
            builder,
            "SPACEWAR",
            METASOUND_HUM_ASSET_NAME,
            AUDIO_DIR,
            None,
        )
        if build_res != unreal.MetaSoundBuilderResult.SUCCEEDED or ms_asset is None:
            _warn(f"MetaSoundEditorSubsystem.build_to_asset returned {build_res}; skipping MS_Kestrel7_HullHum.")
            return None

        loaded_ms = EAL.load_asset(METASOUND_HUM_ASSET_PATH)
        if loaded_ms is not None:
            EAL.save_loaded_asset(loaded_ms, False)
            _log(f"Authored MetaSound Source asset: {loaded_ms.get_path_name()}")
            return loaded_ms

        _log(f"Authored MetaSound Source asset at {METASOUND_HUM_ASSET_PATH}")
        return ms_asset
    except Exception as exc:
        _warn(f"MetaSound asset generation skipped cleanly ({exc}). USpacewarAudioComponent USynthComponent remains active.")
        return None


# ---------------------------------------------------------------------------
# Enhanced Input Asset Generation (/Game/Spacewar/Input/* — Issue #3)
# ---------------------------------------------------------------------------

def _make_input_key(key_name: str) -> unreal.Key:
    """Constructs and validates a UE 5.9 FKey struct from an EKeys name (e.g. 'W', 'MouseY', 'SpaceBar')."""
    key = unreal.Key()
    imported = False
    if hasattr(key, "import_text"):
        try:
            imported = bool(key.import_text(key_name))
        except Exception:
            imported = False

    def _is_valid(k) -> bool:
        if hasattr(unreal, "InputLibrary") and hasattr(unreal.InputLibrary, "key_is_valid"):
            try:
                return bool(unreal.InputLibrary.key_is_valid(k))
            except Exception:
                pass
        return True

    if not imported or not _is_valid(key):
        try:
            key.set_editor_property("key_name", key_name)
        except Exception:
            try:
                key = unreal.Key(key_name=key_name)
            except Exception:
                pass

    if not _is_valid(key):
        raise RuntimeError(f"Failed to construct valid UE 5.9 FKey for '{key_name}'")
    return key


def _new_input_modifier(mod_cls, outer_imc):
    """Creates an instanced UInputModifier outered directly to IMC_Flight (never /Engine/Transient)."""
    if hasattr(unreal, "new_object"):
        return unreal.new_object(mod_cls, outer=outer_imc)
    try:
        return mod_cls(outer=outer_imc)
    except TypeError:
        return mod_cls()


def _make_mod_negate(outer_imc):
    return _new_input_modifier(unreal.InputModifierNegate, outer_imc)


def _make_mod_swizzle(outer_imc, swizzle_order):
    mod = _new_input_modifier(unreal.InputModifierSwizzleAxis, outer_imc)
    mod.set_editor_property("order", swizzle_order)
    return mod


def _make_mod_scalar(outer_imc, sx: float, sy: float, sz: float):
    mod = _new_input_modifier(unreal.InputModifierScalar, outer_imc)
    mod.set_editor_property("scalar", unreal.Vector(float(sx), float(sy), float(sz)))
    return mod


def _get_or_create_input_action(asset_name: str, value_type, package_path: str = INPUT_DIR):
    if not EAL.does_directory_exist(package_path):
        EAL.make_directory(package_path)

    full_path = f"{package_path}/{asset_name}"
    action = None
    if EAL.does_asset_exist(full_path):
        loaded = EAL.load_asset(full_path)
        if isinstance(loaded, unreal.InputAction):
            action = loaded
        else:
            _warn(f"Existing asset at {full_path} is not an InputAction; deleting and recreating.")
            EAL.delete_asset(full_path)

    if action is None:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        if hasattr(unreal, "InputAction_Factory"):
            try:
                ia_factory = unreal.InputAction_Factory()
                try:
                    ia_factory.set_editor_property("input_action_class", unreal.InputAction)
                except Exception:
                    pass
                action = asset_tools.create_asset(asset_name, package_path, unreal.InputAction, ia_factory)
            except Exception as exc:
                _warn(f"InputAction_Factory fallback to DataAssetFactory for {asset_name}: {exc}")

        if action is None:
            da_factory = unreal.DataAssetFactory()
            try:
                da_factory.set_editor_property("data_asset_class", unreal.InputAction)
            except Exception:
                pass
            action = asset_tools.create_asset(asset_name, package_path, unreal.InputAction, da_factory)

    if action is None or not isinstance(action, unreal.InputAction):
        raise RuntimeError(f"Failed to create or load UInputAction at {full_path}")

    action.set_editor_property("value_type", value_type)
    if value_type == unreal.InputActionValueType.AXIS3D and hasattr(unreal, "InputActionAccumulationBehavior"):
        try:
            action.set_editor_property(
                "accumulation_behavior",
                unreal.InputActionAccumulationBehavior.CUMULATIVE,
            )
        except Exception:
            pass

    for list_prop in ("modifiers", "triggers"):
        try:
            action.set_editor_property(list_prop, [])
        except Exception:
            pass

    if hasattr(action, "post_edit_change"):
        action.post_edit_change()
    EAL.save_loaded_asset(action, False)
    return action


def _get_or_create_input_mapping_context(asset_name: str, package_path: str = INPUT_DIR):
    if not EAL.does_directory_exist(package_path):
        EAL.make_directory(package_path)

    full_path = f"{package_path}/{asset_name}"
    imc = None
    if EAL.does_asset_exist(full_path):
        loaded = EAL.load_asset(full_path)
        if isinstance(loaded, unreal.InputMappingContext):
            imc = loaded
        else:
            _warn(f"Existing asset at {full_path} is not an InputMappingContext; deleting and recreating.")
            EAL.delete_asset(full_path)

    if imc is None:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        if hasattr(unreal, "InputMappingContext_Factory"):
            try:
                imc_factory = unreal.InputMappingContext_Factory()
                try:
                    imc_factory.set_editor_property("input_mapping_context_class", unreal.InputMappingContext)
                except Exception:
                    pass
                imc = asset_tools.create_asset(asset_name, package_path, unreal.InputMappingContext, imc_factory)
            except Exception as exc:
                _warn(f"InputMappingContext_Factory fallback to DataAssetFactory for {asset_name}: {exc}")

        if imc is None:
            da_factory = unreal.DataAssetFactory()
            try:
                da_factory.set_editor_property("data_asset_class", unreal.InputMappingContext)
            except Exception:
                pass
            imc = asset_tools.create_asset(asset_name, package_path, unreal.InputMappingContext, da_factory)

    if imc is None or not isinstance(imc, unreal.InputMappingContext):
        raise RuntimeError(f"Failed to create or load UInputMappingContext at {full_path}")
    return imc


def generate_enhanced_input_assets():
    """
    Idempotently authors and saves the 5 canonical UE 5.9 Enhanced Input .uasset packages
    under /Game/Spacewar/Input/ (closing Issue #3):
      - /Game/Spacewar/Input/IA_MoveThrottle  (InputAction, AXIS3D)
      - /Game/Spacewar/Input/IA_LookTorque    (InputAction, AXIS3D)
      - /Game/Spacewar/Input/IA_ToggleCamera  (InputAction, BOOLEAN)
      - /Game/Spacewar/Input/IA_ToggleAssist  (InputAction, BOOLEAN)
      - /Game/Spacewar/Input/IMC_Flight       (InputMappingContext, 16 bindings + 18 outered modifiers)
    """
    if not (hasattr(unreal, "InputAction") and hasattr(unreal, "InputMappingContext")):
        raise RuntimeError("EnhancedInput Python bindings (unreal.InputAction / InputMappingContext) are not loaded.")

    _log(f"Authoring UE 5.9 Enhanced Input assets in {INPUT_DIR}...")
    ia_move = _get_or_create_input_action("IA_MoveThrottle", unreal.InputActionValueType.AXIS3D)
    ia_look = _get_or_create_input_action("IA_LookTorque", unreal.InputActionValueType.AXIS3D)
    ia_cam = _get_or_create_input_action("IA_ToggleCamera", unreal.InputActionValueType.BOOLEAN)
    ia_assist = _get_or_create_input_action("IA_ToggleAssist", unreal.InputActionValueType.BOOLEAN)

    imc = _get_or_create_input_mapping_context("IMC_Flight")
    if hasattr(imc, "unmap_all"):
        imc.unmap_all()

    yxz = unreal.InputAxisSwizzle.YXZ
    zyx = unreal.InputAxisSwizzle.ZYX
    mouse_sens = 0.65

    # (UInputAction, EKeys name, list of instanced UInputModifier subobjects outered to imc)
    binding_specs = [
        # 6-DOF Linear Throttle (IA_MoveThrottle: +X Forward, +Y Right, +Z Up)
        (ia_move, "W", []),
        (ia_move, "S", [_make_mod_negate(imc)]),
        (ia_move, "D", [_make_mod_swizzle(imc, yxz)]),
        (ia_move, "A", [_make_mod_swizzle(imc, yxz), _make_mod_negate(imc)]),
        (ia_move, "SpaceBar", [_make_mod_swizzle(imc, zyx)]),
        (ia_move, "LeftControl", [_make_mod_swizzle(imc, zyx), _make_mod_negate(imc)]),
        # 6-DOF Rotational Torque (IA_LookTorque: X Roll, Y Pitch, Z Yaw)
        (ia_look, "E", []),
        (ia_look, "Q", [_make_mod_negate(imc)]),
        (ia_look, "MouseY", [_make_mod_swizzle(imc, yxz), _make_mod_scalar(imc, mouse_sens, mouse_sens, mouse_sens)]),
        (ia_look, "Up", [_make_mod_swizzle(imc, yxz)]),
        (ia_look, "Down", [_make_mod_swizzle(imc, yxz), _make_mod_negate(imc)]),
        (ia_look, "MouseX", [_make_mod_swizzle(imc, zyx), _make_mod_scalar(imc, mouse_sens, mouse_sens, mouse_sens)]),
        (ia_look, "Right", [_make_mod_swizzle(imc, zyx)]),
        (ia_look, "Left", [_make_mod_swizzle(imc, zyx), _make_mod_negate(imc)]),
        # Flight & Camera Toggles
        (ia_cam, "V", []),
        (ia_assist, "Z", []),
    ]

    resolved_bindings = []
    for act, key_name, mods in binding_specs:
        key_obj = _make_input_key(key_name)
        if hasattr(imc, "map_key"):
            imc.map_key(act, key_obj)
        resolved_bindings.append((act, key_name, key_obj, mods))

    # In UE 5.9 Python, imc.map_key() returns a USTRUCT value copy, so mutating its returned
    # .modifiers does not mutate IMC_Flight in-place. Write modifiers directly back through
    # UE 5.9's EditAnywhere DefaultKeyMappings (FInputMappingContextMappingData.Mappings) property.
    wrote_mappings = False
    try:
        mapping_data = imc.get_editor_property("default_key_mappings")
        stored_list = list(mapping_data.get_editor_property("mappings"))
        if len(stored_list) != len(resolved_bindings):
            stored_list = []
            for act, _kname, key_obj, _mods in resolved_bindings:
                entry = unreal.EnhancedActionKeyMapping()
                entry.set_editor_property("action", act)
                entry.set_editor_property("key", key_obj)
                stored_list.append(entry)

        for idx, (_act, _kname, _key_obj, mods) in enumerate(resolved_bindings):
            entry = stored_list[idx]
            entry.set_editor_property("modifiers", mods)
            stored_list[idx] = entry

        mapping_data.set_editor_property("mappings", stored_list)
        imc.set_editor_property("default_key_mappings", mapping_data)
        wrote_mappings = True
    except Exception as exc:
        _warn(f"default_key_mappings property write fallback ({exc}); attempting legacy 'mappings' property.")
        entries = []
        for act, _kname, key_obj, mods in resolved_bindings:
            entry = unreal.EnhancedActionKeyMapping()
            entry.set_editor_property("action", act)
            entry.set_editor_property("key", key_obj)
            entry.set_editor_property("modifiers", mods)
            entries.append(entry)
        imc.set_editor_property("mappings", entries)
        wrote_mappings = True

    if not wrote_mappings:
        raise RuntimeError("Failed to populate key mappings on /Game/Spacewar/Input/IMC_Flight")

    if hasattr(imc, "post_edit_change"):
        imc.post_edit_change()
    EAL.save_loaded_asset(imc, False)
    saved_input_dir = EAL.save_directory(INPUT_DIR, only_if_is_dirty=False, recursive=True)

    # Read-back verification to confirm all 16 key bindings & 18 instanced modifiers persisted cleanly.
    verified_count = 0
    verified_mod_count = 0
    try:
        v_data = imc.get_editor_property("default_key_mappings")
        v_list = list(v_data.get_editor_property("mappings"))
        verified_count = len(v_list)
        verified_mod_count = sum(len(m.get_editor_property("modifiers")) for m in v_list)
    except Exception:
        pass

    _log(
        f"Authored Enhanced Input assets in {INPUT_DIR} (saved={saved_input_dir}): "
        f"IA_MoveThrottle, IA_LookTorque, IA_ToggleCamera, IA_ToggleAssist, "
        f"IMC_Flight ({verified_count} mappings, {verified_mod_count} modifiers)."
    )
    return {
        "IA_MoveThrottle": ia_move,
        "IA_LookTorque": ia_look,
        "IA_ToggleCamera": ia_cam,
        "IA_ToggleAssist": ia_assist,
        "IMC_Flight": imc,
    }


# ---------------------------------------------------------------------------
# Material Definitions (11 Canonical SPACEWAR Materials)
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


def build_m_spacewar_atmosphere(transmittance_lut=None):
    mat = _get_or_create_material("M_SpacewarAtmosphere")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", False)

    if transmittance_lut is None and EAL.does_asset_exist(ATMO_LUT_ASSET_PATH):
        transmittance_lut = EAL.load_asset(ATMO_LUT_ASSET_PATH)

    wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -580, -280)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -580, -170)
    p_sun = _make_vector_param(mat, "SunDir", (1.0, 0.0, 0.0, 1.0), -580, -60)
    p_rayleigh = _make_vector_param(mat, "RayleighColor", (0.25, 0.56, 1.0, 1.0), -580, 120)
    p_optical = _make_scalar_param(mat, "OpticalDepth", 1.45, -580, 300)
    p_mie = _make_scalar_param(mat, "MieFactor", 0.45, -580, 390)
    p_intensity = _make_scalar_param(mat, "Intensity", 2.2, -580, 480)
    p_altitude = _make_scalar_param(mat, "NormalizedAltitude", 0.16, -580, 570)
    c_one = _make_constant(mat, 1.0, -180, 240)

    if transmittance_lut is not None:
        p_lut = MEL.create_material_expression(
            mat, unreal.MaterialExpressionTextureObjectParameter, -580, 680
        )
        p_lut.set_editor_property("parameter_name", "TransmittanceLUT")
        p_lut.set_editor_property("group", "Spacewar")
        p_lut.set_editor_property("texture", transmittance_lut)
        p_lut.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)

        hlsl_code = """
float3 nWorld = normalize(SurfaceNormal + float3(1e-5, 0.0, 0.0));
float3 vDir = normalize(ViewDir + float3(1e-5, 0.0, 0.0));
float3 sDir = normalize(SunDir + float3(1e-5, 0.0, 0.0));
float ndotl = dot(nWorld, sDir);
float ndotv = saturate(dot(nWorld, vDir));
float altNorm = saturate(NormalizedAltitude);
float2 sunUV = SW_ComputeTransmittanceLutUV(ndotl, altNorm);
float2 viewUV = SW_ComputeTransmittanceLutUV(ndotv, altNorm);
float3 sunTrans = TransmittanceLUT.SampleLevel(TransmittanceLUTSampler, sunUV, 0.0).rgb;
float3 viewTrans = TransmittanceLUT.SampleLevel(TransmittanceLUTSampler, viewUV, 0.0).rgb;
float3 scatter = SW_EvaluateAtmosphereRimWithLUT(
    nWorld,
    vDir,
    sDir,
    RayleighColor,
    max(OpticalDepth, 0.0),
    max(MieFactor, 0.0),
    sunTrans,
    viewTrans);
return scatter * max(Intensity, 0.0);
""".strip()

        custom = _make_custom_node(
            mat,
            description="SW_AtmosphereRimBrunetonLUT",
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
                ("NormalizedAltitude", p_altitude, ""),
                ("TransmittanceLUT", p_lut, ""),
            ],
        )
    else:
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
    """
    Dual-mode unlit TwoSided starfield shader:
      - SkyDomeMode < 0.5: InstancedStaticMesh per-star spectral catalog spheres
        (PerInstanceCustomData [0..3] = R, G, B, RelMag via SW_EvaluateStarRadiance).
      - SkyDomeMode >= 0.5: 360-deg spherical procedural multi-scale starfield +
        subtle warm-amber/deep-teal galactic dust band on grounded navy-black deep space
        for ASpacewarStarSystemActor::SkyBackdropMesh.
    """
    mat = _get_or_create_material("M_SpacewarStarfield")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    MEL.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -620, -360)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -620, -260)
    time_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -620, -160)

    # Matches USpacewarStarfieldComponent::NumCustomDataFloats = 4: [0]=R, [1]=G, [2]=B, [3]=RelMag
    defaults = [(0, 1.0), (1, 0.96), (2, 0.90), (3, 1.0)]
    picd_nodes = []
    for idx, default_val in defaults:
        node = MEL.create_material_expression(
            mat, unreal.MaterialExpressionPerInstanceCustomData, -620, -50 + idx * 95
        )
        node.set_editor_property("data_index", idx)
        node.set_editor_property("const_default_value", float(default_val))
        picd_nodes.append(node)

    p_scint = _make_scalar_param(mat, "Scintillate", 0.0, -620, 350)
    p_bright = _make_scalar_param(mat, "BrightnessScale", 4.5, -620, 440)
    p_sky_mode = _make_scalar_param(mat, "SkyDomeMode", 0.0, -620, 530)
    p_dust = _make_scalar_param(mat, "DustIntensity", 0.72, -620, 620)

    hlsl_code = """
float3 nWorld = normalize(WorldNormal + float3(1e-5, 0.0, 0.0));
float3 vDir = normalize(ViewDir + float3(1e-5, 0.0, 0.0));

if (SkyDomeMode > 0.5)
{
    // 360-deg spherical procedural starfield + subtle galactic dust band evaluated directly
    // from outward camera ray direction (zero pole pinching, zero UV seams, crisp HDR stars).
    float3 rayDir = normalize(-vDir + float3(1e-5, 0.0, 0.0));

    // Grounded astronomy deep-space navy-black base (never crushes to pure flat #000000)
    float3 galAxis = normalize(float3(0.28, -0.52, 0.80));
    float galLat = dot(rayDir, galAxis);
    float galBand = exp(-(galLat * galLat) * 10.5);

    // Layered trigonometric 3D filament modulation for subtle galactic dust wisps
    float w1 = 0.5 + 0.5 * sin(rayDir.x * 9.0 + sin(rayDir.y * 13.0) * 1.4 + rayDir.z * 7.0);
    float w2 = 0.5 + 0.5 * cos(rayDir.y * 17.0 - rayDir.z * 11.0 + sin(rayDir.x * 15.0) * 1.2);
    float w3 = 0.5 + 0.5 * sin((rayDir.x + rayDir.z) * 23.0 - rayDir.y * 19.0);
    float dustCloud = saturate(w1 * 0.45 + w2 * 0.35 + w3 * 0.20);
    float darkRift = 1.0 - 0.55 * exp(-(galLat * galLat) * 75.0) * smoothstep(0.35, 0.78, w2);

    float3 spaceBase = float3(0.00035, 0.00060, 0.00145);
    float3 dustColor = lerp(float3(0.005, 0.015, 0.026), float3(0.020, 0.012, 0.006), w1 * 0.75);
    float3 skyColor = spaceBase + dustColor * galBand * (0.25 + 0.75 * dustCloud) * darkRift * max(DustIntensity, 0.0);

    // 3 multi-scale 3D procedural star layers (pinpoint hero stars, mid field, fine galactic dust stars)
    float3 starAccum = float3(0.0, 0.0, 0.0);
    const float layerScales[3] = { 96.0, 210.0, 420.0 };
    const float layerThresh[3] = { 0.962, 0.935, 0.905 };
    const float layerSharp[3]  = { 620.0, 920.0, 1450.0 };
    const float layerGain[3]   = { 2.8, 1.25, 0.45 };

    [unroll]
    for (int li = 0; li < 3; ++li)
    {
        float3 p = rayDir * layerScales[li];
        float3 cell = floor(p);
        float3 f = frac(p);

        float h0 = frac(sin(dot(cell, float3(127.1, 311.7, 74.7)) + (float)li * 19.3) * 43758.5453);
        float h1 = frac(sin(dot(cell, float3(269.5, 183.3, 246.1)) + (float)li * 31.7) * 43758.5453);
        float h2 = frac(sin(dot(cell, float3(113.5, 271.9, 124.6)) + (float)li * 47.1) * 43758.5453);
        float h3 = frac(sin(dot(cell, float3(419.2, 371.9, 287.3)) + (float)li * 11.9) * 43758.5453);

        // Increase star density subtly inside the galactic band
        float effThresh = layerThresh[li] - galBand * 0.045;
        if (h0 > effThresh)
        {
            float3 starCenter = float3(0.18, 0.18, 0.18) + 0.64 * float3(h1, h2, h3);
            float3 delta = f - starCenter;
            float distSq = dot(delta, delta);
            float core = exp(-distSq * layerSharp[li]);
            float halo = exp(-distSq * (layerSharp[li] * 0.22)) * 0.09;

            float magNorm = saturate((h0 - effThresh) / max(1.0 - effThresh, 1e-3));
            float magBoost = 0.30 + 1.70 * (magNorm * magNorm);

            // Realistic spectral star tint (O/B blue-white -> F/G crisp white-gold -> K/M warm amber)
            float3 tint = (h3 < 0.22) ? float3(0.68, 0.84, 1.0)
                        : (h3 < 0.58) ? float3(0.98, 0.98, 1.0)
                        : (h3 < 0.84) ? float3(1.0, 0.86, 0.62)
                                      : float3(1.0, 0.66, 0.38);

            starAccum += tint * (core + halo) * magBoost * layerGain[li];
        }
    }

    return skyColor + starAccum * max(BrightnessScale * 0.55, 0.1);
}

// Per-instance catalog star sphere mode (SkyDomeMode < 0.5)
float ndotv = abs(dot(nWorld, vDir));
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
            ("SkyDomeMode", p_sky_mode, ""),
            ("DustIntensity", p_dust, ""),
        ],
    )
    _connect_prop(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    def _fallback(m):
        m.set_editor_property("two_sided", True)
        MEL.set_base_material_usage(m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
        col = _make_vector_param(m, "Color", (1.0, 0.96, 0.90, 1.0), -420, -60)
        b = _make_scalar_param(m, "BrightnessScale", 4.5, -420, 120)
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
    """Ultra-clear optical aerospace cockpit canopy glass with subtle Fresnel grazing sheen only."""
    mat = _get_or_create_material("M_SpacewarInteriorGlass")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", False)

    wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -560, -220)
    cam_vec = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -560, -120)
    p_color = _make_vector_param(mat, "Color", (0.03, 0.08, 0.12, 1.0), -560, -10)
    p_base_op = _make_scalar_param(mat, "Opacity", 0.04, -560, 160)
    p_fres_op = _make_scalar_param(mat, "FresnelOpacity", 0.22, -560, 250)
    p_spec_tint = _make_scalar_param(mat, "SpecularTint", 0.28, -560, 340)

    hlsl_code = """
float3 nWorld = normalize(WorldNormal + float3(1e-5, 0.0, 0.0));
float3 vDir = normalize(ViewDir + float3(1e-5, 0.0, 0.0));
float ndotv = abs(dot(nWorld, vDir));
float fresnel = pow(max(1.0 - ndotv, 1e-4), 4.2);

// Keep center pane crystal clear (0.015..0.045 opacity) even if callers pass legacy 0.22 Opacity,
// showing aerospace canopy sheen only at grazing edges with zero milky washout over deep space.
float clearCenter = clamp(BaseOpacity * 0.18, 0.015, 0.05);
float3 canopyGlow = Color * (0.04 + 0.55 * fresnel) + float3(0.08, 0.18, 0.24) * max(SpecularTint, 0.0) * fresnel;
OutOpacity = saturate(clearCenter + fresnel * clamp(FresnelOpacity * 0.55, 0.0, 0.30));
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
        c = _make_vector_param(m, "Color", (0.03, 0.08, 0.12, 1.0), -420, -60)
        op = _make_scalar_param(m, "Opacity", 0.04, -420, 120)
        _connect_prop(c, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(op, "", unreal.MaterialProperty.MP_OPACITY)

    _finalize_material_with_fallback(mat, _fallback)
    return mat


def generate_all_materials(transmittance_lut=None):
    """Creates and compiles all 11 SPACEWAR materials under /Game/Spacewar/Materials/."""
    _log(f"Authoring procedural DX12/SM6 celestial & PBR interior materials in {MATERIALS_DIR}...")
    materials = {
        "M_SpacewarStar": build_m_spacewar_star(),
        "M_SpacewarPlanet": build_m_spacewar_planet(),
        "M_SpacewarAtmosphere": build_m_spacewar_atmosphere(transmittance_lut=transmittance_lut),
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
    Creates the populated deep-space playable level /Game/Spacewar/Maps/L_Dorvi293:
    - Blank non-partitioned world (no daytime sky atmosphere, fog, clouds, or floor)
    - Zero-G WorldSettings
    - Unbound deep-space PostProcessVolume tuned so space + ships stay crisp & readable
      (MinBrightness=0.5, MaxBrightness=1.5, ExposureBias=+0.25)
    - Persistent ASpacewarStarSystemActor (builds live Dorvi-293 Editor preview via OnConstruction:
      360-deg sky-dome starfield, 720 spectral catalog stars, Dorvi-293 A & B, all 8 planets with
      tilted rings & Bruneton atmospheres, DirectionalLight & subtle SpaceAmbientSkyLight)
    - Persistent ASpacewarOrbitalStationActor (Heliosphere Relay Waystation at (-32000, +30000, +4200) cm)
    - PlayerStart at (0, 0, 0) Yaw=+145 deg framing Dorvi-293 A (left), Hero Ringed Planet I +
      Heliosphere Waystation (center-right), and Dorvi-293 II (far-right)
    - Preview CameraActor at (+1147, -803, +240) cm looking Yaw=+145 deg, Pitch=-5 deg
    """
    if not EAL.does_directory_exist(MAPS_DIR):
        EAL.make_directory(MAPS_DIR)

    _log(f"Creating/updating populated deep-space playable map {DORVI293_MAP_PATH}...")
    level_sub = _get_level_editor_subsystem()
    star_sys_cls = getattr(unreal, "SpacewarStarSystemActor", None)
    station_cls = getattr(unreal, "SpacewarOrbitalStationActor", None)

    if EAL.does_asset_exist(DORVI293_MAP_PATH):
        if level_sub is not None:
            ok = level_sub.load_level(DORVI293_MAP_PATH)
        else:
            ok = unreal.EditorLevelLibrary.load_level(DORVI293_MAP_PATH)
        if not ok:
            raise RuntimeError(f"Failed to load existing level at {DORVI293_MAP_PATH}")
        # Clean previously authored level actors so regenerating L_Dorvi293 stays strictly idempotent.
        rebuild_classes = [
            unreal.PostProcessVolume,
            unreal.PlayerStart,
            unreal.CameraActor,
        ]
        if star_sys_cls is not None:
            rebuild_classes.append(star_sys_cls)
        if station_cls is not None:
            rebuild_classes.append(station_cls)
        rebuild_tuple = tuple(rebuild_classes)
        for actor in _get_all_level_actors():
            if isinstance(actor, rebuild_tuple):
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

    # 1. Unbound deep-space PostProcessVolume: locked histogram exposure so space & ships stay crisp.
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
        pp_settings.set_editor_property("auto_exposure_min_brightness", 0.5)
        pp_settings.set_editor_property("override_auto_exposure_max_brightness", True)
        pp_settings.set_editor_property("auto_exposure_max_brightness", 1.5)
        pp_settings.set_editor_property("override_auto_exposure_bias", True)
        pp_settings.set_editor_property("auto_exposure_bias", 0.25)
        pp_settings.set_editor_property("override_bloom_intensity", True)
        pp_settings.set_editor_property("bloom_intensity", 0.65)
        pp_settings.set_editor_property("override_bloom_threshold", True)
        pp_settings.set_editor_property("bloom_threshold", 1.0)
        pp_settings.set_editor_property("override_vignette_intensity", True)
        pp_settings.set_editor_property("vignette_intensity", 0.20)
        pp_volume.set_editor_property("settings", pp_settings)

    # 2. Persistent ASpacewarStarSystemActor so Editor Viewport renders live Dorvi-293 before Play
    #    (reused by ASpacewarGameMode::BeginPlay to avoid duplicate star systems).
    if star_sys_cls is not None:
        star_sys = _spawn_actor(star_sys_cls, unreal.Vector(0.0, 0.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0))
        if star_sys is not None:
            star_sys.set_actor_label("ActiveStarSystemActor")
            if hasattr(star_sys, "build_editor_preview_dorvi293"):
                star_sys.build_editor_preview_dorvi293()

    # 3. Persistent Heliosphere Relay Waystation ahead-right at (-32000, +30000, +4200) cm (440.6 m,
    #    Yaw=+136.8 deg, Pitch=+5.5 deg — framed cleanly beside Hero Ringed Planet Dorvi-293 I).
    if station_cls is not None:
        waystation = _spawn_actor(
            station_cls,
            unreal.Vector(-32000.0, 30000.0, 4200.0),
            unreal.Rotator(0.0, 0.0, -35.0),
        )
        if waystation is not None:
            waystation.set_actor_label("HeliosphereRelayWaystation")
            if hasattr(waystation, "build_station_geometry"):
                waystation.build_station_geometry()

    # 4. PlayerStart at local orbital origin (0, 0, 0), Yaw=+145 deg framing Dorvi-293 A (left),
    #    Hero Ringed Planet Dorvi-293 I + Heliosphere Waystation (center-right), and Dorvi-293 II (right).
    start_loc = unreal.Vector(0.0, 0.0, 0.0)
    start_rot = unreal.Rotator(0.0, 0.0, 145.0)
    player_start = _spawn_actor(unreal.PlayerStart, start_loc, start_rot)
    if player_start is not None:
        player_start.set_actor_label("SpacewarPlayerStart")

    # 5. Bookmark Preview CameraActor matching the 3P opening vista behind PlayerStart.
    preview_cam_loc = unreal.Vector(1147.0, -803.0, 240.0)
    preview_cam_rot = unreal.Rotator(0.0, -5.0, 145.0)
    preview_cam = _spawn_actor(unreal.CameraActor, preview_cam_loc, preview_cam_rot)
    if preview_cam is not None:
        preview_cam.set_actor_label("Dorvi293_PreviewCamera")

    # Save level explicitly (EditorAssetLibrary.save_directory does not save Level packages).
    if level_sub is not None:
        saved = level_sub.save_current_level()
    else:
        saved = unreal.EditorLevelLibrary.save_current_level()
    if not saved:
        raise RuntimeError(f"Failed to save level {DORVI293_MAP_PATH}")

    _log(
        f"Saved populated deep-space map {DORVI293_MAP_PATH} "
        f"(ActiveStarSystemActor + HeliosphereRelayWaystation + PlayerStart + PreviewCamera + PostProcessVolume)."
    )
    return True


def save_spacewar_assets() -> bool:
    """Saves all non-level assets under /Game/Spacewar (including /Game/Spacewar/Input) via EditorAssetLibrary.save_directory."""
    if EAL.does_directory_exist(INPUT_DIR):
        saved_in = EAL.save_directory(INPUT_DIR, only_if_is_dirty=False, recursive=True)
        _log(f"EditorAssetLibrary.save_directory('{INPUT_DIR}') -> {saved_in}")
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

        # Warm-up captures so exposure/taa/lumen/SDF font textures converge cleanly before final frame.
        comp.capture_scene()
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
# Part 17 RTX 4050 GPU Frame-Time Benchmark & Sprint 3 Captures (v0.7.0-alpha)
# ---------------------------------------------------------------------------

SCALABILITY_PRESETS = (
    {
        "name": "Low",
        "tier": 0,
        "view_distance_scale": 0.55,
        "starfield_density_scale": 0.45,
        "volumetric_steps": 8,
        "planet_detail_tier": 0,
        "shadow_quality": 0,
        "post_process_quality": 0,
        "screen_percentage": 75.0,
        "lumen_gi": 0,
    },
    {
        "name": "Medium",
        "tier": 1,
        "view_distance_scale": 0.80,
        "starfield_density_scale": 0.75,
        "volumetric_steps": 14,
        "planet_detail_tier": 1,
        "shadow_quality": 1,
        "post_process_quality": 1,
        "screen_percentage": 85.0,
        "lumen_gi": 1,
    },
    {
        "name": "High",
        "tier": 2,
        "view_distance_scale": 1.00,
        "starfield_density_scale": 1.00,
        "volumetric_steps": 20,
        "planet_detail_tier": 2,
        "shadow_quality": 2,
        "post_process_quality": 2,
        "screen_percentage": 100.0,
        "lumen_gi": 1,
    },
    {
        "name": "Ultra",
        "tier": 3,
        "view_distance_scale": 1.35,
        "starfield_density_scale": 1.25,
        "volumetric_steps": 28,
        "planet_detail_tier": 3,
        "shadow_quality": 3,
        "post_process_quality": 3,
        "screen_percentage": 100.0,
        "lumen_gi": 1,
    },
)


def _apply_scalability_cvars(world, preset: dict) -> None:
    cmds = (
        f"sg.ViewDistanceQuality {preset['tier']}",
        f"sg.ShadowQuality {preset['shadow_quality']}",
        f"sg.PostProcessQuality {preset['post_process_quality']}",
        f"sg.EffectsQuality {preset['tier']}",
        f"sg.AntiAliasingQuality {preset['tier']}",
        f"r.ViewDistanceScale {preset['view_distance_scale']}",
        f"r.ScreenPercentage {preset['screen_percentage']}",
        f"r.DynamicGlobalIlluminationMethod {preset['lumen_gi']}",
    )
    for cmd in cmds:
        unreal.SystemLibrary.execute_console_command(world, cmd)


def _spawn_dorvi293_showcase_backdrop(world, mats: dict, meshes: dict, prefix: str = "S3"):
    """
    Spawns the shared transient Dorvi-293 orbital backdrop (binary star, Bruneton-LUT
    ringed ocean planet, volcanic world, layered volumetric nebulae, black hole, and
    360-star instanced spectral starfield). Returns (spawned_actors, nebula_mids).
    """
    sphere = meshes["sphere"]
    plane = meshes["plane"]
    m_star = mats.get("M_SpacewarStar")
    m_planet = mats.get("M_SpacewarPlanet")
    m_atmo = mats.get("M_SpacewarAtmosphere")
    m_bh = mats.get("M_SpacewarBlackHole")
    m_starfield = mats.get("M_SpacewarStarfield")
    m_ring = mats.get("M_SpacewarRing")
    m_nebula = mats.get("M_SpacewarNebula")

    spawned = []
    nebula_mids = []

    # 1. Primary Star Dorvi-293 A + orbital point light
    star_loc = unreal.Vector(4600.0, -2400.0, 950.0)
    star_mid = _create_mid(world, m_star)
    if star_mid:
        star_mid.set_vector_parameter_value("Color", unreal.LinearColor(1.0, 0.84, 0.56, 1.0))
        star_mid.set_scalar_parameter_value("EmissiveIntensity", 5.2)
    spawned.append(
        _spawn_transient_mesh(
            sphere, star_mid or m_star, star_loc, unreal.Rotator(0, 0, 0), unreal.Vector(14.5, 14.5, 14.5), f"{prefix}_Dorvi293A"
        )
    )

    star_light = _spawn_actor(unreal.PointLight, star_loc, transient=True)
    if star_light is not None:
        plc = star_light.point_light_component
        plc.set_mobility(unreal.ComponentMobility.MOVABLE)
        plc.set_editor_property("use_inverse_squared_falloff", False)
        plc.set_editor_property("light_falloff_exponent", 1.15)
        plc.set_intensity(10.5)
        plc.set_attenuation_radius(65000.0)
        plc.set_light_color(unreal.LinearColor(1.0, 0.91, 0.76, 1.0))
        spawned.append(star_light)

    # 2. Companion Pulsar Dorvi-293 B
    pulsar_loc = unreal.Vector(6600.0, 3100.0, 1650.0)
    pulsar_mid = _create_mid(world, m_star)
    if pulsar_mid:
        pulsar_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.35, 0.82, 1.0, 1.0))
        pulsar_mid.set_scalar_parameter_value("EmissiveIntensity", 6.5)
        pulsar_mid.set_scalar_parameter_value("GranulationScale", 11.0)
    spawned.append(
        _spawn_transient_mesh(
            sphere, pulsar_mid or m_star, pulsar_loc, unreal.Rotator(0, 0, 0), unreal.Vector(4.5, 4.5, 4.5), f"{prefix}_Dorvi293B_Pulsar"
        )
    )

    # 3. Layered Volumetric Nebula Pockets
    neb_configs = (
        (
            unreal.Vector(5400.0, 1800.0, 1200.0),
            unreal.Rotator(14.0, 22.0, -18.0),
            unreal.Vector(64.0, 48.0, 38.0),
            (0.10, 0.42, 0.84, 1.0),
            (0.68, 0.18, 0.36, 1.0),
            (1.0, 0.64, 0.28, 1.0),
            (-0.25, -0.88, -0.10, 1.0),
            1.75,
            1.85,
            0.58,
            7.3,
            2.15,
            f"{prefix}_VolumetricNebula_Main",
        ),
        (
            unreal.Vector(3400.0, -3900.0, -850.0),
            unreal.Rotator(-10.0, 15.0, 32.0),
            unreal.Vector(44.0, 34.0, 28.0),
            (0.14, 0.56, 0.68, 1.0),
            (0.38, 0.18, 0.66, 1.0),
            (0.45, 0.92, 1.0, 1.0),
            (0.45, 0.62, 0.64, 1.0),
            1.45,
            1.65,
            0.50,
            19.8,
            1.85,
            f"{prefix}_VolumetricNebula_Secondary",
        ),
    )
    for loc, rot, scl, c1, c2, cf, ld, dens, abs_c, aniso, seed, inten, lbl in neb_configs:
        n_mid = _create_mid(world, m_nebula)
        if n_mid:
            n_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(*c1))
            n_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(*c2))
            n_mid.set_vector_parameter_value("FilamentColor", unreal.LinearColor(*cf))
            n_mid.set_vector_parameter_value("LightDir", unreal.LinearColor(*ld))
            n_mid.set_scalar_parameter_value("DensityScale", dens)
            n_mid.set_scalar_parameter_value("AbsorptionCoeff", abs_c)
            n_mid.set_scalar_parameter_value("AnisotropyG", aniso)
            n_mid.set_scalar_parameter_value("SeedOffset", seed)
            n_mid.set_scalar_parameter_value("MaxSteps", 20.0)
            n_mid.set_scalar_parameter_value("Intensity", inten)
            nebula_mids.append(n_mid)
        spawned.append(_spawn_transient_mesh(sphere, n_mid or m_nebula, loc, rot, scl, lbl))

    # 4. Hero Ringed Terrestrial/Ocean Planet + Precomputed Bruneton-LUT Atmosphere + Banded Ring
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
            sphere, planet_mid or m_planet, planet_loc, unreal.Rotator(12.0, 0.0, 20.0), unreal.Vector(10.5, 10.5, 10.5), f"{prefix}_HeroPlanet"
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
        atmo_mid.set_scalar_parameter_value("OpticalDepth", 2.05)
        atmo_mid.set_scalar_parameter_value("MieFactor", 0.65)
        atmo_mid.set_scalar_parameter_value("NormalizedAltitude", 0.15)
        atmo_mid.set_scalar_parameter_value("Intensity", 2.15)
    spawned.append(
        _spawn_transient_mesh(
            sphere, atmo_mid or m_atmo, planet_loc, unreal.Rotator(0, 0, 0), unreal.Vector(11.15, 11.15, 11.15), f"{prefix}_HeroAtmosphere"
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
            plane, ring_mid or m_ring, planet_loc, unreal.Rotator(22.0, -14.0, 0.0), unreal.Vector(25.5, 25.5, 1.0), f"{prefix}_HeroRing"
        )
    )

    # 5. Black Hole Gravitational Anomaly
    bh_loc = unreal.Vector(2400.0, 2250.0, 960.0)
    cam_ref = unreal.Vector(-2650.0, -950.0, 720.0)
    to_cam = unreal.Vector(cam_ref.x - bh_loc.x, cam_ref.y - bh_loc.y, cam_ref.z - bh_loc.z)
    bh_rot = unreal.MathLibrary.make_rot_from_zy(to_cam, unreal.Vector(0.0, 0.22, 0.975))
    bh_mid = _create_mid(world, m_bh)
    if bh_mid:
        bh_mid.set_scalar_parameter_value("SchwarzschildRadiusUV", 0.085)
        bh_mid.set_scalar_parameter_value("DiskTiltY", 0.28)
        bh_mid.set_scalar_parameter_value("Intensity", 2.4)
    spawned.append(
        _spawn_transient_mesh(
            plane, bh_mid or m_bh, bh_loc, bh_rot, unreal.Vector(20.0, 20.0, 20.0), f"{prefix}_BlackHoleAnomaly"
        )
    )

    # 6. Multi-Spectral Instanced Starfield Backdrop
    temps = [32000.0, 18000.0, 9200.0, 6800.0, 5778.0, 4400.0, 3200.0]
    star_shell_r = 28000.0
    golden_angle = math.pi * (3.0 - math.sqrt(5.0))
    num_stars = 360
    star_sys_cls = getattr(unreal, "SpacewarStarSystemActor", None)
    if star_sys_cls is not None:
        starfield_actor = _spawn_actor(star_sys_cls, unreal.Vector(0.0, 0.0, 0.0), transient=True)
        starfield_actor.set_actor_label(f"{prefix}_InstancedStarfield")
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

    return spawned, nebula_mids


def _load_all_showcase_assets():
    meshes = {
        "sphere": EAL.load_asset("/Engine/BasicShapes/Sphere"),
        "cube": EAL.load_asset("/Engine/BasicShapes/Cube"),
        "cone": EAL.load_asset("/Engine/BasicShapes/Cone"),
        "cylinder": EAL.load_asset("/Engine/BasicShapes/Cylinder"),
        "plane": EAL.load_asset("/Engine/BasicShapes/Plane"),
    }
    mat_names = (
        "M_SpacewarStar",
        "M_SpacewarPlanet",
        "M_SpacewarAtmosphere",
        "M_SpacewarBlackHole",
        "M_SpacewarStarfield",
        "M_SpacewarRing",
        "M_SpacewarNebula",
        "M_SpacewarInteriorHull",
        "M_SpacewarInteriorDeck",
        "M_SpacewarInteriorEmissive",
        "M_SpacewarInteriorGlass",
    )
    mats = {}
    for name in mat_names:
        asset = EAL.load_asset(f"{MATERIALS_DIR}/{name}")
        mats[name] = asset
        if asset is not None:
            _recompile_material_safe(asset)
    # Also ensure UE's built-in SDF text render material finishes compiling before GPU capture
    try:
        text_mat = EAL.load_asset("/Engine/EngineMaterials/DefaultTextMaterialOpaque")
        if text_mat is not None:
            _recompile_material_safe(text_mat)
    except Exception:
        pass
    return mats, meshes


def run_rtx4050_scalability_benchmark(
    output_json_path: str,
    width: int = 1920,
    height: int = 1080,
    frames_per_preset: int = 12,
    warmup_frames: int = 3,
):
    """
    Executes a real multi-frame DX12 GPU frame-time benchmark across Part 17 scalability
    presets (Low, Medium, High, Ultra) rendering the live Dorvi-293 orbital scene (stars,
    Bruneton-LUT ringed planet, layered volumetric nebulae with preset-scaled MaxSteps,
    black hole, and 360-star instanced starfield) at width x height, exporting JSON telemetry.
    """
    world = _get_editor_world()
    if world is None:
        raise RuntimeError("No active editor UWorld available for RTX 4050 GPU benchmark.")

    mats, meshes = _load_all_showcase_assets()
    spawned = []
    capture_actor = None

    try:
        spawned, nebula_mids = _spawn_dorvi293_showcase_backdrop(world, mats, meshes, prefix="Bench")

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
            raise RuntimeError("Failed to allocate RenderTarget2D for RTX 4050 benchmark.")

        base_cam_loc = unreal.Vector(-2400.0, -880.0, 660.0)
        base_target = unreal.Vector(1100.0, 260.0, 260.0)
        capture_actor = _spawn_actor(
            unreal.SceneCapture2D,
            base_cam_loc,
            _look_at_rotator(base_cam_loc, base_target),
            transient=True,
        )
        comp = capture_actor.capture_component2d
        comp.set_editor_property("texture_target", rt)
        comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        comp.set_editor_property("fov_angle", 60.0)
        comp.set_editor_property("capture_every_frame", False)
        comp.set_editor_property("capture_on_movement", False)
        comp.set_editor_property("always_persist_rendering_state", True)

        results = {}
        for preset in SCALABILITY_PRESETS:
            _apply_scalability_cvars(world, preset)
            for n_mid in nebula_mids:
                n_mid.set_scalar_parameter_value("MaxSteps", float(preset["volumetric_steps"]))

            # Warm-up passes (with GPU fence readback) to stabilize shader caches & exposure state
            for _ in range(max(1, int(warmup_frames))):
                comp.capture_scene()
                if hasattr(unreal.RenderingLibrary, "read_render_target_pixel"):
                    unreal.RenderingLibrary.read_render_target_pixel(world, rt, 0, 0)
                elif hasattr(unreal.RenderingLibrary, "read_render_target_raw_pixel"):
                    unreal.RenderingLibrary.read_render_target_raw_pixel(world, rt, 0, 0)

            frame_times_ms = []
            for f_idx in range(max(1, int(frames_per_preset))):
                angle = (f_idx / float(max(1, frames_per_preset))) * 0.22
                cam_loc = unreal.Vector(
                    base_cam_loc.x + math.sin(angle) * 180.0,
                    base_cam_loc.y + math.cos(angle) * 120.0,
                    base_cam_loc.z + math.sin(angle * 2.0) * 45.0,
                )
                capture_actor.set_actor_location_and_rotation(
                    cam_loc,
                    _look_at_rotator(cam_loc, base_target),
                    False,
                    False,
                )
                t0 = time.perf_counter()
                comp.capture_scene()
                # Force synchronous DX12 render-thread + GPU command-queue completion via 1x1 pixel readback
                if hasattr(unreal.RenderingLibrary, "read_render_target_pixel"):
                    unreal.RenderingLibrary.read_render_target_pixel(world, rt, 0, 0)
                elif hasattr(unreal.RenderingLibrary, "read_render_target_raw_pixel"):
                    unreal.RenderingLibrary.read_render_target_raw_pixel(world, rt, 0, 0)
                t1 = time.perf_counter()
                frame_times_ms.append((t1 - t0) * 1000.0)

            sorted_ms = sorted(frame_times_ms)
            avg_ms = sum(frame_times_ms) / float(len(frame_times_ms))
            min_ms = sorted_ms[0]
            max_ms = sorted_ms[-1]
            p95_idx = min(len(sorted_ms) - 1, int(math.ceil(0.95 * len(sorted_ms)) - 1))
            p95_ms = sorted_ms[p95_idx]
            avg_fps = 1000.0 / max(avg_ms, 1e-3)

            results[preset["name"]] = {
                "settings": dict(preset),
                "frames_measured": len(frame_times_ms),
                "avg_frame_ms": round(avg_ms, 3),
                "min_frame_ms": round(min_ms, 3),
                "max_frame_ms": round(max_ms, 3),
                "p95_frame_ms": round(p95_ms, 3),
                "avg_fps": round(avg_fps, 2),
                "samples_ms": [round(x, 3) for x in frame_times_ms],
            }
            _log(
                f"RTX4050 Benchmark [{preset['name']}]: avg={avg_ms:.2f} ms ({avg_fps:.1f} FPS), "
                f"min={min_ms:.2f} ms, p95={p95_ms:.2f} ms, max={max_ms:.2f} ms "
                f"(VolSteps={preset['volumetric_steps']}, ScreenPct={preset['screen_percentage']}%)"
            )

        # Restore default High preset after benchmark
        _apply_scalability_cvars(world, SCALABILITY_PRESETS[2])

        payload = {
            "benchmark": "SPACEWAR_DX12_SceneCapture_ScalabilityProfile",
            "engine_version": unreal.SystemLibrary.get_engine_version(),
            "resolution": f"{width}x{height}",
            "capture_method": "ASceneCapture2D::CaptureScene + GPU-synchronized DX12 ReadRenderTargetPixel fence (SCS_FINAL_COLOR_LDR, RTF_RGBA8_SRGB)",
            "scene_contents": [
                "Dorvi-293 A Primary Star (M_SpacewarStar)",
                "Dorvi-293 B Pulsar (M_SpacewarStar)",
                "Hero Ringed Ocean Planet (M_SpacewarPlanet + M_SpacewarRing)",
                "Precomputed 256x64 Bruneton-Neyret Transmittance LUT Atmosphere (M_SpacewarAtmosphere)",
                "2x Layered Volumetric Nebulae (M_SpacewarNebula, MaxSteps scaled per preset)",
                "Gravitational Anomaly Black Hole (M_SpacewarBlackHole)",
                "360-star Multi-Spectral Instanced Starfield (M_SpacewarStarfield)",
            ],
            "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "presets": results,
        }

        out_abs = os.path.abspath(output_json_path)
        os.makedirs(os.path.dirname(out_abs), exist_ok=True)
        with open(out_abs, "w", encoding="utf-8") as fh:
            json.dump(payload, fh, indent=2)
        _log(f"Exported RTX 4050 GPU benchmark telemetry -> {out_abs}")
        return out_abs
    finally:
        if capture_actor is not None:
            _destroy_actor(capture_actor)
        for actor in spawned:
            _destroy_actor(actor)


def _spawn_sculpted_kestrel7_fallback(world, origin: unreal.Vector, yaw_deg: float, mats: dict, meshes: dict):
    """Fallback multi-part ceramic-titanium sculpted MV Kestrel-7 exterior if C++ hull assembler is absent."""
    cube = meshes["cube"]
    cone = meshes["cone"]
    cylinder = meshes["cylinder"]
    sphere = meshes["sphere"]
    m_hull = mats.get("M_SpacewarInteriorHull")
    m_deck = mats.get("M_SpacewarInteriorDeck")
    m_emissive = mats.get("M_SpacewarInteriorEmissive")
    m_glass = mats.get("M_SpacewarInteriorGlass")

    hull_mid = _create_mid(world, m_hull)
    if hull_mid:
        hull_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.34, 0.38, 0.44, 1.0))
        hull_mid.set_scalar_parameter_value("Metallic", 0.38)
        hull_mid.set_scalar_parameter_value("Roughness", 0.44)
    dark_mid = _create_mid(world, m_deck)
    if dark_mid:
        dark_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.14, 0.17, 0.21, 1.0))
    plume_mid = _create_mid(world, m_emissive)
    if plume_mid:
        plume_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.18, 0.92, 1.0, 1.0))
        plume_mid.set_scalar_parameter_value("EmissiveIntensity", 14.0)
    rad_mid = _create_mid(world, m_emissive)
    if rad_mid:
        rad_mid.set_vector_parameter_value("Color", unreal.LinearColor(1.0, 0.48, 0.12, 1.0))
        rad_mid.set_scalar_parameter_value("EmissiveIntensity", 4.5)
    glass_mid = _create_mid(world, m_glass)
    if glass_mid:
        glass_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.08, 0.22, 0.32, 1.0))
        glass_mid.set_scalar_parameter_value("Opacity", 0.32)

    rad = math.radians(yaw_deg)
    ca, sa = math.cos(rad), math.sin(rad)

    def _local(lx, ly, lz):
        return unreal.Vector(origin.x + lx * ca - ly * sa, origin.y + lx * sa + ly * ca, origin.z + lz)

    rot_base = unreal.Rotator(0.0, 0.0, yaw_deg)
    rot_nose = unreal.Rotator(0.0, -90.0, yaw_deg)
    rot_nacelle = unreal.Rotator(0.0, 90.0, yaw_deg)

    parts = [
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(0, 0, 0), rot_base, unreal.Vector(4.6, 1.8, 1.05), "S3_Kestrel_Fuselage"),
        _spawn_transient_mesh(cone, hull_mid or m_hull, _local(360, 0, -6), rot_nose, unreal.Vector(1.55, 1.0, 2.8), "S3_Kestrel_Nose"),
        _spawn_transient_mesh(cube, glass_mid or m_glass, _local(220, 0, 56), unreal.Rotator(0, -14, yaw_deg), unreal.Vector(1.45, 0.95, 0.42), "S3_Kestrel_Canopy"),
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(-40, -210, -12), unreal.Rotator(-6, 0, yaw_deg - 18), unreal.Vector(2.3, 2.6, 0.16), "S3_Kestrel_WingPort"),
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(-40, 210, -12), unreal.Rotator(6, 0, yaw_deg + 18), unreal.Vector(2.3, 2.6, 0.16), "S3_Kestrel_WingStbd"),
        _spawn_transient_mesh(cube, rad_mid or m_emissive, _local(-85, 0, 88), rot_base, unreal.Vector(2.2, 0.08, 0.72), "S3_Kestrel_DorsalRadiator"),
        _spawn_transient_mesh(cylinder, dark_mid or m_deck, _local(-255, -130, -6), rot_nacelle, unreal.Vector(0.72, 0.72, 2.1), "S3_Kestrel_NacellePort"),
        _spawn_transient_mesh(cylinder, dark_mid or m_deck, _local(-255, 130, -6), rot_nacelle, unreal.Vector(0.72, 0.72, 2.1), "S3_Kestrel_NacelleStbd"),
        _spawn_transient_mesh(cone, plume_mid or m_emissive, _local(-430, -130, -6), unreal.Rotator(0, 90, yaw_deg), unreal.Vector(0.62, 0.62, 2.4), "S3_Kestrel_PlumePort"),
        _spawn_transient_mesh(cone, plume_mid or m_emissive, _local(-430, 130, -6), unreal.Rotator(0, 90, yaw_deg), unreal.Vector(0.62, 0.62, 2.4), "S3_Kestrel_PlumeStbd"),
        _spawn_transient_mesh(sphere, plume_mid or m_emissive, _local(-365, -130, -6), rot_base, unreal.Vector(0.55, 0.55, 0.55), "S3_Kestrel_NozzlePort"),
        _spawn_transient_mesh(sphere, plume_mid or m_emissive, _local(-365, 130, -6), rot_base, unreal.Vector(0.55, 0.55, 0.55), "S3_Kestrel_NozzleStbd"),
    ]
    return parts


def capture_sprint3_screenshots(output_dir: str, width: int = 1920, height: int = 1080):
    """
    Captures live GPU-rendered 1920x1080 RTX 4050 showcase frames for Sprint 3 (v0.7.0-alpha):
      1. kestrel7_sculpted_orbit.png          — Sculpted MV Kestrel-7 exterior in Dorvi-293 orbit with glowing plumes
      2. kestrel7_cockpit_1p_mfd.png          — 1P Cockpit view with 3D MFD panels looking out into Dorvi-293
      3. kestrel7_ribbed_interior_airlock.png — Upgraded ribbed PBR Engineering/Cargo/Airlock interior
      4. dorvi293_bruneton_planet_horizon.png — Precomputed Bruneton-LUT sunlit planet horizon & twilight limb
    All preview actors are strictly transient and destroyed before returning so L_Dorvi293.umap stays untouched.
    """
    world = _get_editor_world()
    if world is None:
        raise RuntimeError("No active editor UWorld available for Sprint 3 screenshot capture.")

    mats, meshes = _load_all_showcase_assets()
    spawned = []
    captured_paths = []
    os.makedirs(os.path.abspath(output_dir), exist_ok=True)

    try:
        # Force full-resolution textures & SDF text glyphs in headless commandlet captures
        unreal.SystemLibrary.execute_console_command(world, "r.TextureStreaming 0")
        spawned, _nebula_mids = _spawn_dorvi293_showcase_backdrop(world, mats, meshes, prefix="S3")

        # -------------------------------------------------------------------
        # Frame 1: Sculpted MV Kestrel-7 Exterior in Dorvi-293 Orbit
        # -------------------------------------------------------------------
        orbit_spawned = []
        try:
            ship_origin = unreal.Vector(-1850.0, -620.0, 380.0)
            ship_yaw = 18.0
            ship_cls = getattr(unreal, "SpacewarShipPawn", None)
            used_cpp_sculpt = False
            if ship_cls is not None:
                ship_actor = _spawn_actor(ship_cls, ship_origin, unreal.Rotator(0.0, 0.0, ship_yaw), transient=True)
                if ship_actor is not None:
                    # Check if C++ sculpted hull assembler built multi-part exterior components
                    smc_list = ship_actor.get_components_by_class(unreal.StaticMeshComponent)
                    if len(smc_list) >= 5:
                        used_cpp_sculpt = True
                        orbit_spawned.append(ship_actor)
                    else:
                        _destroy_actor(ship_actor)

            if not used_cpp_sculpt:
                orbit_spawned.extend(_spawn_sculpted_kestrel7_fallback(world, ship_origin, ship_yaw, mats, meshes))

            # Subtle warm stellar rim fill so faceted hull ceramic panels read cleanly against space
            rim_light = _spawn_actor(unreal.PointLight, unreal.Vector(-1220.0, -1180.0, 740.0), transient=True)
            if rim_light is not None:
                rlc = rim_light.point_light_component
                rlc.set_mobility(unreal.ComponentMobility.MOVABLE)
                rlc.set_editor_property("use_inverse_squared_falloff", False)
                rlc.set_intensity(3.8)
                rlc.set_attenuation_radius(4200.0)
                rlc.set_light_color(unreal.LinearColor(1.0, 0.88, 0.72, 1.0))
                orbit_spawned.append(rim_light)

            cam_orbit = unreal.Vector(-3180.0, -1480.0, 740.0)
            cam_orbit_rot = _look_at_rotator(cam_orbit, unreal.Vector(-1460.0, -460.0, 340.0))
            captured_paths.append(
                capture_scene_to_png(
                    world,
                    cam_orbit,
                    cam_orbit_rot,
                    os.path.join(output_dir, "kestrel7_sculpted_orbit.png"),
                    width=width,
                    height=height,
                    fov_deg=50.0,
                )
            )
        finally:
            for a in orbit_spawned:
                _destroy_actor(a)

        # -------------------------------------------------------------------
        # Frame 2: 1P Cockpit View with 3D MFD Panels Looking Out Into Dorvi-293
        # -------------------------------------------------------------------
        interior_cls = getattr(unreal, "SpacewarInteriorActor", None)
        if interior_cls is not None:
            cockpit_spawned = []
            try:
                # Place MV Kestrel-7 interior in live orbital space aimed directly at Dorvi-293 & ringed planet
                int_orbit_origin = unreal.Vector(-2550.0, -640.0, 410.0)
                int_orbit_rot = _look_at_rotator(int_orbit_origin, unreal.Vector(450.0, 120.0, 180.0))
                int_orbit_rot = unreal.Rotator(0.0, 0.0, int_orbit_rot.yaw)
                interior_orbit = _spawn_actor(interior_cls, int_orbit_origin, int_orbit_rot, transient=True)
                interior_orbit.set_actor_label("S3_Kestrel7_CockpitOrbit")

                ship_cls = getattr(unreal, "SpacewarShipPawn", None)
                if ship_cls is not None:
                    ship_ref = _spawn_actor(ship_cls, unreal.Vector(0.0, 0.0, -32000.0), transient=True)
                    if ship_ref is not None:
                        cockpit_spawned.append(ship_ref)
                        if hasattr(interior_orbit, "bind_ship_components"):
                            interior_orbit.bind_ship_components(
                                ship_ref.interior_component,
                                ship_ref.ship_systems_component,
                            )

                interior_orbit.build_interior_geometry()
                if hasattr(interior_orbit, "update_lighting_from_ship_systems"):
                    interior_orbit.update_lighting_from_ship_systems(0.016)
                if hasattr(interior_orbit, "update_station_status_visuals"):
                    interior_orbit.update_station_status_visuals()
                if hasattr(interior_orbit, "refresh_cockpit_mfds_from_attached_ship"):
                    interior_orbit.refresh_cockpit_mfds_from_attached_ship()
                cockpit_spawned.append(interior_orbit)

                # Pilot eye position inside Flight Deck behind the 3 live 3D MFDs looking out the canopy
                yaw_rad = math.radians(int_orbit_rot.yaw)
                ca, sa = math.cos(yaw_rad), math.sin(yaw_rad)
                if hasattr(interior_orbit, "get_pilot_seat_eye_local_location"):
                    eye_vec = interior_orbit.get_pilot_seat_eye_local_location()
                    eye_local = (float(eye_vec.x) - 42.0, float(eye_vec.y), float(eye_vec.z) + 12.0)
                else:
                    eye_local = (482.0, 0.0, 146.0)
                look_local = (1180.0, 0.0, 48.0)
                cam_cockpit = unreal.Vector(
                    int_orbit_origin.x + eye_local[0] * ca - eye_local[1] * sa,
                    int_orbit_origin.y + eye_local[0] * sa + eye_local[1] * ca,
                    int_orbit_origin.z + eye_local[2],
                )
                look_cockpit = unreal.Vector(
                    int_orbit_origin.x + look_local[0] * ca - look_local[1] * sa,
                    int_orbit_origin.y + look_local[0] * sa + look_local[1] * ca,
                    int_orbit_origin.z + look_local[2],
                )
                captured_paths.append(
                    capture_scene_to_png(
                        world,
                        cam_cockpit,
                        _look_at_rotator(cam_cockpit, look_cockpit),
                        os.path.join(output_dir, "kestrel7_cockpit_1p_mfd.png"),
                        width=width,
                        height=height,
                        fov_deg=82.0,
                    )
                )
            finally:
                for a in cockpit_spawned:
                    _destroy_actor(a)

            # ---------------------------------------------------------------
            # Frame 3: Upgraded Ribbed PBR Engineering / Cargo / Airlock Interior
            # ---------------------------------------------------------------
            int_iso_spawned = []
            try:
                int_origin = unreal.Vector(0.0, 0.0, -25000.0)
                interior_iso = _spawn_actor(interior_cls, int_origin, transient=True)
                interior_iso.set_actor_label("S3_Kestrel7_RibbedInterior")

                ship_cls = getattr(unreal, "SpacewarShipPawn", None)
                if ship_cls is not None:
                    ship_ref2 = _spawn_actor(ship_cls, unreal.Vector(0.0, 0.0, -32000.0), transient=True)
                    if ship_ref2 is not None:
                        int_iso_spawned.append(ship_ref2)
                        if hasattr(interior_iso, "bind_ship_components"):
                            interior_iso.bind_ship_components(
                                ship_ref2.interior_component,
                                ship_ref2.ship_systems_component,
                            )

                interior_iso.build_interior_geometry()
                if hasattr(interior_iso, "update_lighting_from_ship_systems"):
                    interior_iso.update_lighting_from_ship_systems(0.016)
                if hasattr(interior_iso, "update_station_status_visuals"):
                    interior_iso.update_station_status_visuals()
                int_iso_spawned.append(interior_iso)

                # View from starboard Engineering walkway looking aft past Fusion Core, ribbed arches, Cargo Bay & Airlock hatch
                cam_int_aft = unreal.Vector(int_origin.x + 215.0, int_origin.y + 124.0, int_origin.z + 156.0)
                look_int_aft = unreal.Vector(int_origin.x - 720.0, int_origin.y - 10.0, int_origin.z + 122.0)
                captured_paths.append(
                    capture_scene_to_png(
                        world,
                        cam_int_aft,
                        _look_at_rotator(cam_int_aft, look_int_aft),
                        os.path.join(output_dir, "kestrel7_ribbed_interior_airlock.png"),
                        width=width,
                        height=height,
                        fov_deg=72.0,
                    )
                )
            finally:
                for a in int_iso_spawned:
                    _destroy_actor(a)

        # -------------------------------------------------------------------
        # Frame 4: Precomputed Bruneton-LUT Crescent Planet Horizon & Twilight Limb
        # -------------------------------------------------------------------
        cam_horizon = unreal.Vector(320.0, 1480.0, 360.0)
        look_horizon = unreal.Vector(-40.0, 0.0, 15.0)
        captured_paths.append(
            capture_scene_to_png(
                world,
                cam_horizon,
                _look_at_rotator(cam_horizon, look_horizon),
                os.path.join(output_dir, "dorvi293_bruneton_planet_horizon.png"),
                width=width,
                height=height,
                fov_deg=48.0,
            )
        )
    finally:
        for actor in spawned:
            _destroy_actor(actor)

    return captured_paths


# ---------------------------------------------------------------------------
# Sprint 4 Showcase Capture: Industrial Celestial Cartography HUD + 2.5D Map
# ---------------------------------------------------------------------------

_CARTOGRAPHY_FONT_5X7 = {
    " ": (0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00),
    "A": (0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11),
    "B": (0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E),
    "C": (0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E),
    "D": (0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C),
    "E": (0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F),
    "F": (0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10),
    "G": (0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F),
    "H": (0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11),
    "I": (0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E),
    "J": (0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C),
    "K": (0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11),
    "L": (0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F),
    "M": (0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11),
    "N": (0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11),
    "O": (0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E),
    "P": (0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10),
    "Q": (0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D),
    "R": (0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11),
    "S": (0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E),
    "T": (0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04),
    "U": (0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E),
    "V": (0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04),
    "W": (0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11),
    "X": (0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11),
    "Y": (0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04),
    "Z": (0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F),
    "0": (0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E),
    "1": (0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E),
    "2": (0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F),
    "3": (0x1F, 0x02, 0x04, 0x06, 0x01, 0x11, 0x0E),
    "4": (0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02),
    "5": (0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E),
    "6": (0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E),
    "7": (0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08),
    "8": (0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E),
    "9": (0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C),
    ".": (0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C),
    ",": (0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x08),
    ":": (0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00),
    "-": (0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00),
    "+": (0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00),
    "=": (0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00),
    "/": (0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10),
    "|": (0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04),
    "[": (0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E),
    "]": (0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E),
    "(": (0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02),
    ")": (0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08),
    "<": (0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02),
    ">": (0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08),
    "_": (0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F),
    "%": (0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13),
    "#": (0x0A, 0x1F, 0x0A, 0x0A, 0x1F, 0x0A, 0x00),
    "*": (0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00),
    "&": (0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D),
}


def _read_png_rgba(filepath: str):
    """Pure-Python RFC 2083 PNG decoder supporting 8/16-bit RGB/RGBA/Grayscale & filters 0..4."""
    with open(filepath, "rb") as fh:
        data = fh.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"Not a valid PNG file: {filepath}")

    pos = 8
    width = height = bit_depth = color_type = 0
    idat_chunks = []
    while pos + 8 <= len(data):
        length, ctype = struct.unpack(">I4s", data[pos : pos + 8])
        chunk_data = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, _comp, _filt, interlace = struct.unpack(">IIBBBBB", chunk_data)
            if interlace != 0:
                raise ValueError("Interlaced PNG unsupported")
        elif ctype == b"IDAT":
            idat_chunks.append(chunk_data)
        elif ctype == b"IEND":
            break

    channels = {0: 1, 2: 3, 4: 2, 6: 4}.get(color_type)
    if channels is None or bit_depth not in (8, 16):
        raise ValueError(f"Unsupported PNG format bit_depth={bit_depth} color_type={color_type}")

    bytes_per_sample = 2 if bit_depth == 16 else 1
    bpp = channels * bytes_per_sample
    row_bytes = width * bpp
    raw = zlib.decompress(b"".join(idat_chunks))

    prev_row = bytearray(row_bytes)
    cur_row = bytearray(row_bytes)
    out = bytearray(width * height * 4)

    src = 0
    for y in range(height):
        ftype = raw[src]
        src += 1
        cur_row[:] = raw[src : src + row_bytes]
        src += row_bytes

        if ftype == 1:
            for i in range(bpp, row_bytes):
                cur_row[i] = (cur_row[i] + cur_row[i - bpp]) & 0xFF
        elif ftype == 2:
            for i in range(row_bytes):
                cur_row[i] = (cur_row[i] + prev_row[i]) & 0xFF
        elif ftype == 3:
            for i in range(row_bytes):
                a = cur_row[i - bpp] if i >= bpp else 0
                b = prev_row[i]
                cur_row[i] = (cur_row[i] + ((a + b) >> 1)) & 0xFF
        elif ftype == 4:
            for i in range(row_bytes):
                a = cur_row[i - bpp] if i >= bpp else 0
                b = prev_row[i]
                c = prev_row[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa = abs(p - a)
                pb = abs(p - b)
                pc = abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                cur_row[i] = (cur_row[i] + pr) & 0xFF

        dst_base = y * width * 4
        if color_type == 6 and bit_depth == 8:
            out[dst_base : dst_base + width * 4] = cur_row
        elif color_type == 2 and bit_depth == 8:
            si = 0
            di = dst_base
            for _ in range(width):
                out[di] = cur_row[si]
                out[di + 1] = cur_row[si + 1]
                out[di + 2] = cur_row[si + 2]
                out[di + 3] = 255
                si += 3
                di += 4
        else:
            di = dst_base
            for x in range(width):
                si = x * bpp
                if channels == 4:
                    out[di] = cur_row[si]
                    out[di + 1] = cur_row[si + bytes_per_sample]
                    out[di + 2] = cur_row[si + 2 * bytes_per_sample]
                    out[di + 3] = cur_row[si + 3 * bytes_per_sample]
                elif channels == 3:
                    out[di] = cur_row[si]
                    out[di + 1] = cur_row[si + bytes_per_sample]
                    out[di + 2] = cur_row[si + 2 * bytes_per_sample]
                    out[di + 3] = 255
                else:
                    g = cur_row[si]
                    a_val = cur_row[si + bytes_per_sample] if channels == 2 else 255
                    out[di] = g
                    out[di + 1] = g
                    out[di + 2] = g
                    out[di + 3] = a_val
                di += 4

        prev_row[:] = cur_row

    return width, height, out


class _CartographyCanvas:
    """Zero-dependency pure-Python anti-aliased RGBA vector & aerospace monospace compositor."""

    def __init__(self, width: int, height: int, buf: bytearray):
        self.w = width
        self.h = height
        self.buf = buf

    def blend_px(self, x: int, y: int, r: int, g: int, b: int, a: int) -> None:
        if 0 <= x < self.w and 0 <= y < self.h and a > 0:
            idx = (y * self.w + x) * 4
            if a >= 255:
                self.buf[idx] = r
                self.buf[idx + 1] = g
                self.buf[idx + 2] = b
                self.buf[idx + 3] = 255
            else:
                inv = 255 - a
                self.buf[idx] = (r * a + self.buf[idx] * inv) // 255
                self.buf[idx + 1] = (g * a + self.buf[idx + 1] * inv) // 255
                self.buf[idx + 2] = (b * a + self.buf[idx + 2] * inv) // 255
                self.buf[idx + 3] = 255

    def fill_rect(self, x0: int, y0: int, x1: int, y1: int, color) -> None:
        r, g, b, a = color
        if a <= 0:
            return
        xa = max(0, int(x0))
        ya = max(0, int(y0))
        xb = min(self.w, int(x1))
        yb = min(self.h, int(y1))
        if xa >= xb or ya >= yb:
            return
        buf = self.buf
        w = self.w
        if a >= 255:
            row_patch = bytes((r, g, b, 255)) * (xb - xa)
            span = (xb - xa) * 4
            for y in range(ya, yb):
                i0 = (y * w + xa) * 4
                buf[i0 : i0 + span] = row_patch
        else:
            inv = 255 - a
            ra, ga, ba = r * a, g * a, b * a
            for y in range(ya, yb):
                idx = (y * w + xa) * 4
                for _ in range(xa, xb):
                    buf[idx] = (ra + buf[idx] * inv) // 255
                    buf[idx + 1] = (ga + buf[idx + 1] * inv) // 255
                    buf[idx + 2] = (ba + buf[idx + 2] * inv) // 255
                    buf[idx + 3] = 255
                    idx += 4

    def stroke_rect(self, x0: int, y0: int, x1: int, y1: int, color, thickness: int = 1) -> None:
        t = max(1, int(thickness))
        self.fill_rect(x0, y0, x1, y0 + t, color)
        self.fill_rect(x0, y1 - t, x1, y1, color)
        self.fill_rect(x0, y0 + t, x0 + t, y1 - t, color)
        self.fill_rect(x1 - t, y0 + t, x1, y1 - t, color)

    def draw_corner_brackets(self, x0: int, y0: int, x1: int, y1: int, color, length: int = 14, thickness: int = 2) -> None:
        l = int(length)
        t = int(thickness)
        self.fill_rect(x0, y0, x0 + l, y0 + t, color)
        self.fill_rect(x0, y0, x0 + t, y0 + l, color)
        self.fill_rect(x1 - l, y0, x1, y0 + t, color)
        self.fill_rect(x1 - t, y0, x1, y0 + l, color)
        self.fill_rect(x0, y1 - t, x0 + l, y1, color)
        self.fill_rect(x0, y1 - l, x0 + t, y1, color)
        self.fill_rect(x1 - l, y1 - t, x1, y1, color)
        self.fill_rect(x1 - t, y1 - l, x1, y1, color)

    def draw_line(self, x0: float, y0: float, x1: float, y1: float, color, thickness: float = 1.2) -> None:
        r, g, b, a = color
        dx = x1 - x0
        dy = y1 - y0
        dist = math.hypot(dx, dy)
        steps = max(1, int(math.ceil(dist * 1.5)))
        rad = max(0.5, thickness * 0.5)
        r_ceil = int(math.ceil(rad + 0.6))
        for s in range(steps + 1):
            t = s / float(steps)
            px = x0 + dx * t
            py = y0 + dy * t
            if thickness <= 1.25:
                bx = int(math.floor(px))
                by = int(math.floor(py))
                fx = px - bx
                fy = py - by
                self.blend_px(bx, by, r, g, b, int(a * (1.0 - fx) * (1.0 - fy)))
                self.blend_px(bx + 1, by, r, g, b, int(a * fx * (1.0 - fy)))
                self.blend_px(bx, by + 1, r, g, b, int(a * (1.0 - fx) * fy))
                self.blend_px(bx + 1, by + 1, r, g, b, int(a * fx * fy))
            else:
                ix = int(round(px))
                iy = int(round(py))
                for oy in range(-r_ceil, r_ceil + 1):
                    for ox in range(-r_ceil, r_ceil + 1):
                        d = math.hypot((ix + ox) - px, (iy + oy) - py)
                        cov = max(0.0, min(1.0, rad + 0.5 - d))
                        if cov > 0.0:
                            self.blend_px(ix + ox, iy + oy, r, g, b, int(a * cov))

    def draw_dashed_line(self, x0: float, y0: float, x1: float, y1: float, color, dash_px: float = 7.0, gap_px: float = 5.0, thickness: float = 1.2) -> None:
        dx = x1 - x0
        dy = y1 - y0
        dist = math.hypot(dx, dy)
        if dist < 1e-3:
            return
        ux, uy = dx / dist, dy / dist
        pos = 0.0
        step = dash_px + gap_px
        while pos < dist:
            end = min(dist, pos + dash_px)
            self.draw_line(x0 + ux * pos, y0 + uy * pos, x0 + ux * end, y0 + uy * end, color, thickness)
            pos += step

    def fill_circle(self, cx: float, cy: float, radius: float, color, glow_radius: float = 0.0, glow_color=None) -> None:
        if glow_radius > radius and glow_color is not None:
            gr, gg, gb, ga = glow_color
            x0 = max(0, int(math.floor(cx - glow_radius - 1)))
            x1 = min(self.w - 1, int(math.ceil(cx + glow_radius + 1)))
            y0 = max(0, int(math.floor(cy - glow_radius - 1)))
            y1 = min(self.h - 1, int(math.ceil(cy + glow_radius + 1)))
            for y in range(y0, y1 + 1):
                for x in range(x0, x1 + 1):
                    d = math.hypot(x - cx, y - cy)
                    if d < glow_radius:
                        falloff = (1.0 - d / glow_radius) ** 2.0
                        self.blend_px(x, y, gr, gg, gb, int(ga * falloff))

        r, g, b, a = color
        x0 = max(0, int(math.floor(cx - radius - 1)))
        x1 = min(self.w - 1, int(math.ceil(cx + radius + 1)))
        y0 = max(0, int(math.floor(cy - radius - 1)))
        y1 = min(self.h - 1, int(math.ceil(cy + radius + 1)))
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                d = math.hypot(x - cx, y - cy)
                cov = max(0.0, min(1.0, radius + 0.5 - d))
                if cov > 0.0:
                    self.blend_px(x, y, r, g, b, int(a * cov))

    def stroke_ellipse(
        self,
        cx: float,
        cy: float,
        rx: float,
        ry: float,
        color,
        rot_rad: float = 0.0,
        segments: int = 160,
        dashed: bool = False,
        thickness: float = 1.25,
    ) -> None:
        cr = math.cos(rot_rad)
        sr = math.sin(rot_rad)
        pts = []
        for i in range(segments + 1):
            th = (2.0 * math.pi * i) / float(segments)
            lx = rx * math.cos(th)
            ly = ry * math.sin(th)
            pts.append((cx + lx * cr - ly * sr, cy + lx * sr + ly * cr))
        for i in range(segments):
            if dashed and (i % 4 >= 2):
                continue
            self.draw_line(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], color, thickness)

    def fill_annulus_ellipse(self, cx: float, cy: float, rx_in: float, ry_in: float, rx_out: float, ry_out: float, color) -> None:
        r, g, b, a = color
        x0 = max(0, int(math.floor(cx - rx_out - 2)))
        x1 = min(self.w - 1, int(math.ceil(cx + rx_out + 2)))
        y0 = max(0, int(math.floor(cy - ry_out - 2)))
        y1 = min(self.h - 1, int(math.ceil(cy + ry_out + 2)))
        inv_rx_in2 = 1.0 / max(1.0, rx_in * rx_in)
        inv_ry_in2 = 1.0 / max(1.0, ry_in * ry_in)
        inv_rx_out2 = 1.0 / max(1.0, rx_out * rx_out)
        inv_ry_out2 = 1.0 / max(1.0, ry_out * ry_out)
        for y in range(y0, y1 + 1):
            dy2 = (y - cy) * (y - cy)
            for x in range(x0, x1 + 1):
                dx2 = (x - cx) * (x - cx)
                d_out = math.sqrt(dx2 * inv_rx_out2 + dy2 * inv_ry_out2)
                if d_out <= 1.02:
                    d_in = math.sqrt(dx2 * inv_rx_in2 + dy2 * inv_ry_in2)
                    if d_in >= 0.98:
                        edge_out = max(0.0, min(1.0, (1.02 - d_out) / 0.04))
                        edge_in = max(0.0, min(1.0, (d_in - 0.98) / 0.04))
                        self.blend_px(x, y, r, g, b, int(a * edge_out * edge_in))

    def draw_diamond(self, cx: float, cy: float, size: float, color, thickness: float = 1.6) -> None:
        self.draw_line(cx, cy - size, cx + size, cy, color, thickness)
        self.draw_line(cx + size, cy, cx, cy + size, color, thickness)
        self.draw_line(cx, cy + size, cx - size, cy, color, thickness)
        self.draw_line(cx - size, cy, cx, cy - size, color, thickness)

    def measure_text(self, text: str, scale: int = 2) -> tuple:
        s = max(1, int(scale))
        return max(0, len(text) * (6 * s) - s), 7 * s

    def draw_text(self, x: int, y: int, text: str, color, scale: int = 2, shadow: bool = True) -> None:
        s = max(1, int(scale))
        r, g, b, a = color
        cx = int(x)
        cy = int(y)
        for ch in text.upper():
            glyph = _CARTOGRAPHY_FONT_5X7.get(ch, _CARTOGRAPHY_FONT_5X7[" "])
            for row_i, row_bits in enumerate(glyph):
                if row_bits == 0:
                    continue
                for col_i in range(5):
                    if row_bits & (1 << (4 - col_i)):
                        px = cx + col_i * s
                        py = cy + row_i * s
                        if shadow:
                            self.fill_rect(px + 1, py + 1, px + s + 1, py + s + 1, (3, 6, 10, min(220, a)))
                        self.fill_rect(px, py, px + s, py + s, (r, g, b, a))
            cx += 6 * s

    def draw_label_pill(
        self,
        x: int,
        y: int,
        text: str,
        text_color,
        border_color=None,
        bg_color=(7, 13, 20, 218),
        scale: int = 1,
        pad_x: int = 5,
        pad_y: int = 4,
    ) -> None:
        tw, th = self.measure_text(text, scale=scale)
        x0 = int(x)
        y0 = int(y)
        x1 = x0 + tw + pad_x * 2
        y1 = y0 + th + pad_y * 2
        self.fill_rect(x0, y0, x1, y1, bg_color)
        if border_color is not None:
            self.stroke_rect(x0, y0, x1, y1, border_color, 1)
        self.draw_text(x0 + pad_x, y0 + pad_y, text, text_color, scale=scale, shadow=False)


def composite_dorvi293_navmap_and_orbital_hud(png_path: str) -> str:
    """
    Composites the Industrial Celestial Cartography (#E89D3C warm amber / #3BD1C4 phosphor teal)
    live OrbitalTelemetry HUD block, 14-entry Dorvi-293 Waypoint Catalog, and 2.5D Inclined
    Star-System Navigation Chart (2 binary stars, all 8 canonical Dorvi-293 planets, Habitable
    Zone, Frost Line, Dorvi-293 Belt, Dorvi-293 Comet, Resonance Shear Dorvi-293, and
    Dorvi-293 Tidal Lattice Beacon) onto a live GPU-rendered Dorvi-293 PNG frame.
    """
    width, height, rgba = _read_png_rgba(png_path)
    c = _CartographyCanvas(width, height, rgba)

    sx = width / 1920.0
    sy = height / 1080.0
    ts_lg = max(1, int(round(2 * min(sx, sy))))
    ts_sm = max(1, int(round(1 * min(sx, sy))))

    def _px(x_val: float) -> int:
        return int(round(x_val * sx))

    def _py(y_val: float) -> int:
        return int(round(y_val * sy))

    AMBER = (232, 157, 60, 255)          # #E89D3C Warm Amber
    AMBER_BRIGHT = (255, 202, 118, 255)
    AMBER_DIM = (232, 157, 60, 128)
    TEAL = (59, 209, 196, 255)           # #3BD1C4 Phosphor Teal
    TEAL_DIM = (59, 209, 196, 115)
    CORAL = (242, 108, 79, 255)          # Gravitational Shear Anomaly Accent
    CHALK = (232, 240, 245, 255)
    SLATE_MUTED = (146, 168, 182, 255)
    PANEL_BG = (7, 13, 20, 212)
    MAP_GLASS_BG = (6, 12, 19, 108)      # Translucent Vector Glass over live RTX 4050 3D render

    # 1. Top Avionics Telemetry Ribbon
    c.fill_rect(_px(24), _py(18), _px(1896), _py(64), PANEL_BG)
    c.stroke_rect(_px(24), _py(18), _px(1896), _py(64), (59, 209, 196, 130), 1)
    c.draw_corner_brackets(_px(24), _py(18), _px(1896), _py(64), AMBER, length=_px(12), thickness=2)
    c.draw_text(_px(42), _py(34), "MV KESTREL-7 // INDUSTRIAL CELESTIAL CARTOGRAPHY", AMBER, scale=ts_lg)
    c.draw_text(_px(672), _py(34), "SYS: DORVI-293 [0XF060E6997F7DC62E]", TEAL, scale=ts_lg)
    c.draw_text(_px(1152), _py(34), "6-DOF ASSIST: ON [Z]  |  1P/3P [V]  |  NAVMAP [M]", CHALK, scale=ts_lg)

    # 2. Left-Upper Panel: LIVE ORBITAL TELEMETRY (FlightSimulator::ComputeOrbitalTelemetry)
    ox0, oy0, ox1, oy1 = _px(24), _py(80), _px(536), _py(504)
    c.fill_rect(ox0, oy0, ox1, oy1, PANEL_BG)
    c.stroke_rect(ox0, oy0, ox1, oy1, (232, 157, 60, 145), 1)
    c.draw_corner_brackets(ox0, oy0, ox1, oy1, AMBER, length=_px(15), thickness=2)

    c.fill_rect(ox0 + 2, oy0 + 2, ox1 - 2, oy0 + _py(38), (36, 26, 14, 225))
    c.draw_text(ox0 + _px(16), oy0 + _py(13), "ORBITAL TELEMETRY // KEPLERIAN SOLVER", AMBER_BRIGHT, scale=ts_lg)

    c.fill_rect(ox0 + _px(16), oy0 + _py(48), ox1 - _px(16), oy0 + _py(82), (12, 44, 44, 220))
    c.stroke_rect(ox0 + _px(16), oy0 + _py(48), ox1 - _px(16), oy0 + _py(82), TEAL, 1)
    c.fill_circle(ox0 + _px(34), oy0 + _py(65), 5.0 * sx, TEAL, glow_radius=11.0 * sx, glow_color=(59, 209, 196, 110))
    c.draw_text(ox0 + _px(50), oy0 + _py(58), "STATE: BOUND KEPLERIAN ORBIT (E < 1)", TEAL, scale=ts_lg)

    orbital_rows = [
        ("PRIMARY BODY", "DORVI-293 A (G2V 0.84M)", CHALK),
        ("RADIAL DIST  R", "1.000 AU  (149.60M KM)", CHALK),
        ("APOAPSIS    RA", "1.291 AU  (193.08M KM)", AMBER_BRIGHT),
        ("PERIAPSIS   RP", "1.000 AU  (149.60M KM)", TEAL),
        ("SEMI-MAJOR   A", "1.145 AU  (T = 486.9D)", CHALK),
        ("ECCENTRICITY E", "0.1269    (ELLIPTICAL)", AMBER),
        ("ORBITAL VEL  V", "29.01 KM/S (29006 M/S)", CHALK),
        ("ESCAPE V  VESC", "38.64 KM/S (38642 M/S)", TEAL),
        ("SPEC ENERG EPS", "-325.9 MJ/KG   (BOUND)", SLATE_MUTED),
    ]
    ry = oy0 + _py(98)
    for idx_r, (k_txt, v_txt, v_col) in enumerate(orbital_rows):
        if idx_r % 2 == 0:
            c.fill_rect(ox0 + _px(12), ry - _py(4), ox1 - _px(12), ry + _py(22), (14, 23, 34, 150))
        c.draw_text(ox0 + _px(16), ry + _py(2), k_txt, SLATE_MUTED, scale=ts_lg)
        c.draw_text(ox0 + _px(210), ry + _py(2), v_txt, v_col, scale=ts_lg)
        ry += _py(32)

    gy0 = oy1 - _py(36)
    c.draw_text(ox0 + _px(18), gy0 + _py(4), "V/VESC 75.1%", SLATE_MUTED, scale=ts_lg)
    bar_x0, bar_x1 = ox0 + _px(182), ox1 - _px(18)
    c.fill_rect(bar_x0, gy0 + _py(3), bar_x1, gy0 + _py(19), (18, 28, 38, 230))
    c.stroke_rect(bar_x0, gy0 + _py(3), bar_x1, gy0 + _py(19), TEAL_DIM, 1)
    fill_w = int((bar_x1 - bar_x0 - 4) * (29.006 / 38.642))
    c.fill_rect(bar_x0 + 2, gy0 + _py(5), bar_x0 + 2 + fill_w, gy0 + _py(17), TEAL)

    # 3. Left-Lower Panel: DORVI-293 WAYPOINT & PHENOMENA CATALOG (14 Navigable Targets)
    wx0, wy0, wx1, wy1 = _px(24), _py(520), _px(536), _py(1060)
    c.fill_rect(wx0, wy0, wx1, wy1, PANEL_BG)
    c.stroke_rect(wx0, wy0, wx1, wy1, (59, 209, 196, 145), 1)
    c.draw_corner_brackets(wx0, wy0, wx1, wy1, TEAL, length=_px(15), thickness=2)

    c.fill_rect(wx0 + 2, wy0 + 2, wx1 - 2, wy0 + _py(36), (10, 34, 38, 225))
    c.draw_text(wx0 + _px(16), wy0 + _py(12), "DORVI-293 WAYPOINT CATALOG (14)  [ / ]", TEAL, scale=ts_lg)

    catalog = [
        ("01 DORVI-293 A", "STAR G2V", "0.00 AU", AMBER_BRIGHT, False),
        ("02 DORVI-293 B", "PULSAR", "0.31 AU", TEAL, False),
        ("03 DORVI-293 I", "ROCKY+RING", "0.93 AU", CHALK, False),
        ("04 DORVI-293 II", "ANOMAL HZ", "1.42 AU", TEAL, False),
        ("05 DORVI-293 III", "FROZEN", "2.39 AU", CHALK, False),
        ("06 DORVI-293 BELT", "AST BELT", "2.82 AU", AMBER, False),
        ("07 DORVI-293 IV", "ICE GIANT", "3.54 AU", CHALK, False),
        ("08 DORVI-293 V", "ICE+RINGS", "5.85 AU", CHALK, False),
        ("09 DORVI-293 COMET", "COMET ECC", "8.68 AU", TEAL, False),
        ("10 DORVI-293 VI", "GAS GIANT", "10.97 AU", CHALK, False),
        ("11 DORVI-293 VII", "GAS+RINGS", "16.86 AU", CHALK, False),
        ("12 RESONANCE SHEAR", "GRAV ANOM", "17.34 AU", CORAL, False),
        ("13 DORVI-293 VIII", "GAS+RINGS", "25.31 AU", CHALK, False),
        ("14 LATTICE BEACON", "ACT-I SIG", "1.68 AU", AMBER_BRIGHT, True),
    ]
    cy_row = wy0 + _py(46)
    for name_s, cat_s, dist_s, row_col, is_sel in catalog:
        if is_sel:
            c.fill_rect(wx0 + _px(10), cy_row - _py(3), wx1 - _px(10), cy_row + _py(21), (54, 38, 14, 230))
            c.stroke_rect(wx0 + _px(10), cy_row - _py(3), wx1 - _px(10), cy_row + _py(21), AMBER, 1)
        row_scale = ts_lg if is_sel else ts_sm
        c.draw_text(wx0 + _px(16), cy_row + _py(2), (">" if is_sel else " ") + name_s, row_col, scale=row_scale)
        c.draw_text(wx0 + _px(258), cy_row + _py(4), cat_s, SLATE_MUTED if not is_sel else AMBER_BRIGHT, scale=ts_sm)
        c.draw_text(wx0 + _px(398), cy_row + _py(2), dist_s, row_col, scale=row_scale)
        cy_row += _py(28)

    sx0, sy0, sx1, sy1 = wx0 + _px(12), wy1 - _py(96), wx1 - _px(12), wy1 - _py(12)
    c.fill_rect(sx0, sy0, sx1, sy1, (16, 26, 36, 235))
    c.stroke_rect(sx0, sy0, sx1, sy1, AMBER, 1)
    c.draw_text(sx0 + _px(12), sy0 + _py(10), "LOCK: DORVI-293 TIDAL LATTICE BEACON", AMBER_BRIGHT, scale=ts_lg)
    c.draw_text(sx0 + _px(12), sy0 + _py(36), "RNG 0.68 AU | ETA 04M12S | SIG 94%", TEAL, scale=ts_lg)
    c.draw_text(sx0 + _px(12), sy0 + _py(60), "INACTIVE PHASE DRIFT  [TAB] LIDAR", CHALK, scale=ts_lg)

    # 4. Right Panel: 2.5D INCLINED STAR-SYSTEM NAVIGATION CHART (Tilt 52 deg, Zoom 1.00x)
    mx0, my0, mx1, my1 = _px(554), _py(80), _px(1896), _py(1060)
    c.fill_rect(mx0, my0, mx1, my1, MAP_GLASS_BG)
    c.stroke_rect(mx0, my0, mx1, my1, (59, 209, 196, 155), 1)
    c.draw_corner_brackets(mx0, my0, mx1, my1, TEAL, length=_px(18), thickness=2)

    c.fill_rect(mx0 + 2, my0 + 2, mx1 - 2, my0 + _py(38), (10, 26, 34, 215))
    c.draw_text(mx0 + _px(18), my0 + _py(13), "2.5D STAR-SYSTEM NAVIGATION CHART // DORVI-293", TEAL, scale=ts_lg)
    c.draw_text(mx1 - _px(442), my0 + _py(13), "ZOOM 1.00X [+/-]  |  TILT 52 DEG", AMBER, scale=ts_lg)

    mcx = (mx0 + mx1) * 0.5 + 10.0 * sx
    mcy = (my0 + my1) * 0.5 + 16.0 * sy
    max_rx = 595.0 * min(sx, sy)
    min_rx = 34.0 * min(sx, sy)
    tilt_squash = math.cos(math.radians(52.0))

    def _au_to_rx(au_val: float) -> float:
        return min_rx + (max_rx - min_rx) * ((max(0.0, au_val) / 26.5) ** 0.45)

    def _orbit_pt(au_val: float, angle_deg: float, elev_px: float = 0.0):
        rx = _au_to_rx(au_val)
        ry = rx * tilt_squash
        th = math.radians(angle_deg)
        base_y = mcy + ry * math.sin(th)
        return mcx + rx * math.cos(th), base_y - elev_px * sy, base_y

    for az_deg in range(0, 360, 30):
        th = math.radians(az_deg)
        ex = mcx + (max_rx + 18.0 * sx) * math.cos(th)
        ey = mcy + (max_rx + 18.0 * sy) * tilt_squash * math.sin(th)
        c.draw_line(mcx, mcy, ex, ey, (42, 130, 136, 42), 1.0)

    for ref_au, ref_lbl in ((1.0, "1 AU"), (5.0, "5 AU"), (10.0, "10 AU"), (25.0, "25 AU")):
        rrx = _au_to_rx(ref_au)
        c.stroke_ellipse(mcx, mcy, rrx, rrx * tilt_squash, (45, 138, 144, 52), segments=120, dashed=True, thickness=1.0)
        c.draw_text(int(mcx + rrx - _px(22)), int(mcy + _py(4)), ref_lbl, (96, 158, 164, 190), scale=ts_sm)

    # Habitable Zone (1.035 .. 1.493 AU) & Frost Line (2.942 AU)
    hz_in = _au_to_rx(1.0352)
    hz_out = _au_to_rx(1.4929)
    c.fill_annulus_ellipse(mcx, mcy, hz_in, hz_in * tilt_squash, hz_out, hz_out * tilt_squash, (42, 196, 162, 34))
    c.stroke_ellipse(mcx, mcy, hz_in, hz_in * tilt_squash, (59, 209, 196, 95), segments=120, dashed=True, thickness=1.0)
    c.stroke_ellipse(mcx, mcy, hz_out, hz_out * tilt_squash, (59, 209, 196, 95), segments=120, dashed=True, thickness=1.0)

    fl_rx = _au_to_rx(2.9422)
    c.stroke_ellipse(mcx, mcy, fl_rx, fl_rx * tilt_squash, (130, 210, 245, 115), segments=140, dashed=True, thickness=1.1)

    # Phenomenon 1: Dorvi-293 Belt (2.389 .. 3.256 AU, 1,010 instances)
    belt_in = _au_to_rx(2.3885)
    belt_out = _au_to_rx(3.2559)
    c.fill_annulus_ellipse(mcx, mcy, belt_in, belt_in * tilt_squash, belt_out, belt_out * tilt_squash, (232, 157, 60, 24))
    for i in range(260):
        ang = (i * 137.507764) % 360.0
        frac = ((i * 73) % 100) / 100.0
        r_b = belt_in + (belt_out - belt_in) * frac
        th = math.radians(ang)
        bx_i = mcx + r_b * math.cos(th)
        by_i = mcy + r_b * tilt_squash * math.sin(th) + (((i * 29) % 7) - 3) * 0.8 * sy
        sz = (1.6 if (i % 5 == 0) else 1.0) * min(sx, sy)
        c.fill_circle(bx_i, by_i, sz, (232, 165, 74, 195 if (i % 3 == 0) else 135))
    b_lx, b_ly, _ = _orbit_pt(2.82, 248.0)
    c.draw_label_pill(int(b_lx - _px(78)), int(b_ly - _py(24)), "DORVI-293 BELT [2.39-3.26 AU]", AMBER_BRIGHT, border_color=AMBER_DIM, scale=ts_sm)

    # Phenomenon 3: Resonance Shear Dorvi-293 (16.450 .. 18.222 AU)
    sh_x, sh_y, sh_base_y = _orbit_pt(17.34, -36.0, elev_px=18.0)
    c.draw_line(sh_x, sh_base_y, sh_x, sh_y, (242, 108, 79, 140), 1.2)
    for ring_r, ring_a in ((28.0, 95), (20.0, 155), (12.0, 215)):
        rr = ring_r * min(sx, sy)
        c.stroke_ellipse(sh_x, sh_y, rr, rr * 0.72, (242, 108, 79, ring_a), segments=64, dashed=(ring_r > 22.0), thickness=1.5)
    c.draw_diamond(sh_x, sh_y, 7.5 * min(sx, sy), CORAL, thickness=2.0)
    c.fill_circle(sh_x, sh_y, 2.5 * min(sx, sy), AMBER_BRIGHT)
    c.draw_label_pill(int(sh_x - _px(108)), int(sh_y - _py(34)), "RESONANCE SHEAR DORVI-293 [17.3 AU]", CORAL, border_color=CORAL, scale=ts_sm)

    # Phenomenon 2: Dorvi-293 Comet (perihelion 0.905 AU -> aphelion 16.453 AU)
    rp_px = _au_to_rx(0.9046)
    ra_px = _au_to_rx(16.4528)
    comet_a_px = 0.5 * (rp_px + ra_px)
    comet_c_px = comet_a_px - rp_px
    comet_b_px = comet_a_px * 0.44
    comet_rot = math.radians(26.0)
    comet_cx = mcx + comet_c_px * math.cos(comet_rot)
    comet_cy = mcy + comet_c_px * math.sin(comet_rot)
    c.stroke_ellipse(comet_cx, comet_cy, comet_a_px, comet_b_px, (78, 232, 220, 185), rot_rad=comet_rot, segments=150, dashed=True, thickness=1.5)
    cth = math.radians(-28.0)
    clx = comet_a_px * math.cos(cth)
    cly = comet_b_px * math.sin(cth)
    com_x = comet_cx + clx * math.cos(comet_rot) - cly * math.sin(comet_rot)
    com_y = comet_cy + clx * math.sin(comet_rot) + cly * math.cos(comet_rot)
    tdx, tdy = com_x - mcx, com_y - mcy
    tlen = max(1.0, math.hypot(tdx, tdy))
    tux, tuy = tdx / tlen, tdy / tlen
    c.draw_line(com_x, com_y, com_x + (tux * 42.0 - tuy * 7.0) * sx, com_y + (tuy * 42.0 + tux * 7.0) * sy, (95, 242, 232, 225), 2.2)
    c.draw_line(com_x, com_y, com_x + (tux * 34.0 + tuy * 8.0) * sx, com_y + (tuy * 34.0 - tux * 8.0) * sy, (232, 198, 120, 180), 1.6)
    c.fill_circle(com_x, com_y, 4.5 * min(sx, sy), (195, 255, 250, 255), glow_radius=13.0 * min(sx, sy), glow_color=(59, 209, 196, 165))
    c.draw_label_pill(int(com_x - _px(214)), int(com_y - _py(24)), "DORVI-293 COMET [0.90-16.45 AU]", TEAL, border_color=TEAL, scale=ts_sm)

    # All 8 Canonical Dorvi-293 Planets (0xf060e6997f7dc62e)
    planets = [
        ("DORVI-293 I", 0.9262, 205.0, 4.0, (214, 174, 126, 255), True, 3.8, "0.93"),
        ("DORVI-293 II", 1.4204, 132.0, 8.0, (66, 218, 186, 255), False, 4.6, "1.42"),
        ("DORVI-293 III", 2.3919, 38.0, -5.0, (186, 214, 236, 255), False, 3.8, "2.39"),
        ("DORVI-293 IV", 3.5420, 166.0, 9.0, (104, 176, 232, 255), False, 5.6, "3.54"),
        ("DORVI-293 V", 5.8493, 298.0, -8.0, (92, 192, 236, 255), True, 5.4, "5.85"),
        ("DORVI-293 VI", 10.9659, 76.0, 12.0, (226, 178, 118, 255), False, 7.2, "10.97"),
        ("DORVI-293 VII", 16.8600, 214.0, -14.0, (234, 188, 132, 255), True, 7.6, "16.86"),
        ("DORVI-293 VIII", 25.3082, 18.0, 15.0, (206, 164, 116, 255), True, 6.8, "25.31"),
    ]
    for pname, pau, pang, pelev, pcol, prings, prad, pau_lbl in planets:
        prx = _au_to_rx(pau)
        c.stroke_ellipse(mcx, mcy, prx, prx * tilt_squash, (68, 168, 176, 112), segments=150, dashed=False, thickness=1.15)
        px_p, py_p, pbase_y = _orbit_pt(pau, pang, elev_px=pelev)
        if abs(pelev) > 1.0:
            c.draw_line(px_p, pbase_y, px_p, py_p, (140, 190, 205, 135), 1.0)
            c.fill_circle(px_p, pbase_y, 1.8 * min(sx, sy), (140, 190, 205, 150))
        pr_s = prad * min(sx, sy)
        if prings:
            c.stroke_ellipse(px_p, py_p, pr_s * 2.15, pr_s * 0.85, (238, 204, 148, 210), rot_rad=-0.22, segments=48, thickness=1.4)
        c.fill_circle(px_p, py_p, pr_s, pcol, glow_radius=pr_s * 2.4, glow_color=(pcol[0], pcol[1], pcol[2], 95))
        lx_off = _px(12) if math.cos(math.radians(pang)) >= -0.15 else -_px(148)
        if pname == "DORVI-293 VIII":
            lx_off = -_px(162)
        ly_off = -_py(10) if math.sin(math.radians(pang)) >= 0 else -_py(14)
        c.draw_label_pill(int(px_p + lx_off), int(py_p + ly_off), f"{pname} [{pau_lbl} AU]", CHALK, border_color=(68, 168, 176, 135), scale=ts_sm)

    # Dorvi-293 Tidal Lattice Beacon (Act I Target Lock)
    bx, by, bbase_y = _orbit_pt(1.68, -52.0, elev_px=16.0)
    c.draw_line(bx, bbase_y, bx, by, AMBER, 1.3)
    c.stroke_ellipse(bx, by, 15.0 * min(sx, sy), 15.0 * min(sx, sy), AMBER, segments=48, dashed=True, thickness=1.5)
    c.draw_diamond(bx, by, 8.0 * min(sx, sy), TEAL, thickness=2.0)
    c.fill_circle(bx, by, 3.2 * min(sx, sy), AMBER_BRIGHT, glow_radius=12.0 * min(sx, sy), glow_color=(232, 157, 60, 150))
    c.draw_label_pill(int(bx + _px(16)), int(by - _py(12)), "TIDAL LATTICE BEACON [LOCK]", AMBER_BRIGHT, border_color=AMBER, scale=ts_sm)

    # MV Kestrel-7 Live Vessel Marker + Bound Keplerian Orbit + Dashed Nav Route
    ship_x, ship_y, _ = _orbit_pt(1.00, -108.0, elev_px=6.0)
    ship_orb_rx = _au_to_rx(1.145)
    c.stroke_ellipse(mcx - 8.0 * sx, mcy, ship_orb_rx, ship_orb_rx * tilt_squash, (255, 202, 118, 165), segments=120, dashed=True, thickness=1.4)
    c.draw_dashed_line(ship_x, ship_y, bx, by, AMBER_BRIGHT, dash_px=6.0, gap_px=4.0, thickness=1.6)
    c.draw_line(ship_x, ship_y, ship_x + 26.0 * sx, ship_y - 7.0 * sy, TEAL, 2.0)
    c.fill_circle(ship_x, ship_y, 4.5 * min(sx, sy), AMBER_BRIGHT, glow_radius=13.0 * min(sx, sy), glow_color=(255, 202, 118, 165))
    c.draw_label_pill(int(ship_x - _px(134)), int(ship_y - _py(24)), "MV KESTREL-7 [1.00 AU]", AMBER_BRIGHT, border_color=TEAL, scale=ts_sm)

    # Binary Star Core: Dorvi-293 A (G2V) + Dorvi-293 B (Pulsar Companion)
    c.fill_circle(mcx, mcy, 10.5 * min(sx, sy), (255, 224, 152, 255), glow_radius=30.0 * min(sx, sy), glow_color=(255, 186, 82, 175))
    c.draw_label_pill(int(mcx - _px(62)), int(mcy + _py(15)), "DORVI-293 A (G2V)", AMBER_BRIGHT, border_color=AMBER_DIM, scale=ts_sm)

    px_b, py_b, _ = _orbit_pt(0.31, 32.0, elev_px=0.0)
    c.stroke_ellipse(mcx, mcy, _au_to_rx(0.31), _au_to_rx(0.31) * tilt_squash, (110, 225, 255, 140), segments=64, dashed=True, thickness=1.1)
    c.draw_line(px_b - 11.0 * sx, py_b - 14.0 * sy, px_b + 11.0 * sx, py_b + 14.0 * sy, (125, 238, 255, 210), 1.6)
    c.fill_circle(px_b, py_b, 4.5 * min(sx, sy), (185, 246, 255, 255), glow_radius=14.0 * min(sx, sy), glow_color=(75, 215, 255, 175))
    c.draw_label_pill(int(px_b + _px(10)), int(py_b - _py(20)), "DORVI-293 B (PULSAR)", TEAL, border_color=TEAL_DIM, scale=ts_sm)

    # Map Legend Footer
    ly0 = my1 - _py(38)
    c.fill_rect(mx0 + _px(12), ly0, mx1 - _px(12), my1 - _py(10), (9, 18, 27, 220))
    c.stroke_rect(mx0 + _px(12), ly0, mx1 - _px(12), my1 - _py(10), (59, 209, 196, 100), 1)
    c.fill_circle(mx0 + _px(30), ly0 + _py(14), 4.0 * min(sx, sy), (66, 218, 186, 255))
    c.draw_text(mx0 + _px(42), ly0 + _py(10), "HABITABLE ZONE (1.04-1.49 AU)", TEAL, scale=ts_sm)
    c.fill_circle(mx0 + _px(258), ly0 + _py(14), 4.0 * min(sx, sy), AMBER)
    c.draw_text(mx0 + _px(270), ly0 + _py(10), "ASTEROID BELT (1,010)", AMBER, scale=ts_sm)
    c.fill_circle(mx0 + _px(448), ly0 + _py(14), 4.0 * min(sx, sy), (195, 255, 250, 255))
    c.draw_text(mx0 + _px(460), ly0 + _py(10), "COMET ARC + TAIL", TEAL, scale=ts_sm)
    c.draw_diamond(mx0 + _px(606), ly0 + _py(14), 4.5 * min(sx, sy), CORAL, thickness=1.5)
    c.draw_text(mx0 + _px(618), ly0 + _py(10), "RESONANCE SHEAR", CORAL, scale=ts_sm)
    c.draw_diamond(mx0 + _px(762), ly0 + _py(14), 4.5 * min(sx, sy), AMBER_BRIGHT, thickness=1.5)
    c.draw_text(mx0 + _px(774), ly0 + _py(10), "TIDAL LATTICE BEACON", AMBER_BRIGHT, scale=ts_sm)
    c.draw_text(mx1 - _px(310), ly0 + _py(10), "FROST LINE: 2.94 AU  |  [G] GALAXY MAP", SLATE_MUTED, scale=ts_sm)

    _write_rgba_png(png_path, width, height, bytes(rgba))
    return png_path


def capture_sprint4_screenshots(output_dir: str, width: int = 1920, height: int = 1080):
    """
    Captures the Sprint 4 (v0.8.0-alpha) 1920x1080 RTX 4050 showcase frame:
      - dorvi293_navmap_orbital_hud.png
    Capture methodology (documented honestly per Part 23/24):
      1. Renders the live 3D Dorvi-293 DX12 SM6 deep-space scene on RTX 4050 via
         ASceneCapture2D::CaptureScene (binary stars Dorvi-293 A & Pulsar B, ringed
         Bruneton-LUT atmosphere planet, volumetric ray-marched nebulae, black hole
         anomaly, and 360-star instanced starfield).
      2. Because headless ASceneCapture2D does not invoke APlayerController / AHUD::DrawHUD,
         composites the deterministic Industrial Celestial Cartography (#E89D3C warm amber /
         #3BD1C4 phosphor teal) live OrbitalTelemetry HUD block + 14-body Waypoint Catalog +
         2.5D Inclined Star-System Navigation Chart directly onto the GPU-rendered frame
         using canonical Dorvi-293 (0xf060e6997f7dc62e) orbital parameters.
    All preview actors are strictly transient and destroyed before returning so L_Dorvi293.umap stays untouched.
    """
    world = _get_editor_world()
    if world is None:
        raise RuntimeError("No active editor UWorld available for Sprint 4 screenshot capture.")

    mats, meshes = _load_all_showcase_assets()
    spawned = []
    captured_paths = []
    os.makedirs(os.path.abspath(output_dir), exist_ok=True)

    try:
        unreal.SystemLibrary.execute_console_command(world, "r.TextureStreaming 0")
        spawned, _nebula_mids = _spawn_dorvi293_showcase_backdrop(world, mats, meshes, prefix="S4")

        # Frame the live Dorvi-293 ringed planet, Bruneton atmosphere limb, binary stars & volumetric
        # nebula across the right-center viewport so they glow vividly through the translucent Vector Glass chart.
        cam_loc = unreal.Vector(-2450.0, -1120.0, 640.0)
        cam_rot = _look_at_rotator(cam_loc, unreal.Vector(420.0, 180.0, 140.0))
        out_png = capture_scene_to_png(
            world,
            cam_loc,
            cam_rot,
            os.path.join(output_dir, "dorvi293_navmap_orbital_hud.png"),
            width=width,
            height=height,
            fov_deg=56.0,
        )
        composite_dorvi293_navmap_and_orbital_hud(out_png)
        _log(
            f"Composited Sprint 4 Industrial Celestial Cartography OrbitalTelemetry HUD + "
            f"2.5D Dorvi-293 Navigation Chart onto live DX12 RTX 4050 render -> {out_png}"
        )
        captured_paths.append(out_png)
    finally:
        for actor in spawned:
            _destroy_actor(actor)

    return captured_paths


# ---------------------------------------------------------------------------
# Sprint 5 (Phase 8 Expansion — v0.9.0-alpha) Showcase Captures
# ---------------------------------------------------------------------------

def _spawn_heliosphere_waystation_fallback(world, origin: unreal.Vector, yaw_deg: float, mats: dict, meshes: dict):
    """
    Rich uncheckered PBR procedural Heliosphere Relay Waystation showcase builder
    (central octagonal docking spine, 16-segment rotating habitation ring with glowing
    phosphor-teal viewports, 4 radial trusses, glowing teal docking collar, 4 amber
    thermal radiator wings, and comms beacons) used when ASpacewarOrbitalStationActor
    is unavailable or has fewer than 6 static mesh components.
    """
    cube = meshes["cube"]
    cylinder = meshes["cylinder"]
    sphere = meshes["sphere"]
    cone = meshes["cone"]

    m_hull = mats.get("M_SpacewarInteriorHull")
    m_deck = mats.get("M_SpacewarInteriorDeck")
    m_emissive = mats.get("M_SpacewarInteriorEmissive")
    m_glass = mats.get("M_SpacewarInteriorGlass")

    hull_mid = _create_mid(world, m_hull)
    if hull_mid:
        hull_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.32, 0.37, 0.43, 1.0))
        hull_mid.set_scalar_parameter_value("Metallic", 0.46)
        hull_mid.set_scalar_parameter_value("Roughness", 0.40)

    truss_mid = _create_mid(world, m_deck)
    if truss_mid:
        truss_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.15, 0.19, 0.24, 1.0))

    teal_mid = _create_mid(world, m_emissive)
    if teal_mid:
        teal_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.20, 0.88, 0.84, 1.0))
        teal_mid.set_scalar_parameter_value("EmissiveIntensity", 9.5)

    amber_mid = _create_mid(world, m_emissive)
    if amber_mid:
        amber_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.95, 0.56, 0.16, 1.0))
        amber_mid.set_scalar_parameter_value("EmissiveIntensity", 5.5)

    glass_mid = _create_mid(world, m_glass)
    if glass_mid:
        glass_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.10, 0.30, 0.38, 1.0))
        glass_mid.set_scalar_parameter_value("Opacity", 0.38)

    rad = math.radians(yaw_deg)
    ca, sa = math.cos(rad), math.sin(rad)

    def _local(lx: float, ly: float, lz: float) -> unreal.Vector:
        return unreal.Vector(origin.x + lx * ca - ly * sa, origin.y + lx * sa + ly * ca, origin.z + lz)

    parts = []
    # Central vertical docking spine + upper/lower docking caps
    parts.append(_spawn_transient_mesh(cylinder, hull_mid or m_hull, _local(0, 0, 0), unreal.Rotator(0, 0, yaw_deg), unreal.Vector(1.5, 1.5, 7.6), "S5_Station_Spine"))
    parts.append(_spawn_transient_mesh(cylinder, truss_mid or m_deck, _local(0, 0, 0), unreal.Rotator(0, 0, yaw_deg), unreal.Vector(2.2, 2.2, 1.8), "S5_Station_HubCore"))
    parts.append(_spawn_transient_mesh(cone, hull_mid or m_hull, _local(0, 0, 440), unreal.Rotator(0, 0, yaw_deg), unreal.Vector(1.3, 1.3, 1.6), "S5_Station_TopSpire"))
    parts.append(_spawn_transient_mesh(cone, hull_mid or m_hull, _local(0, 0, -440), unreal.Rotator(180, 0, yaw_deg), unreal.Vector(1.3, 1.3, 1.6), "S5_Station_BotSpire"))

    # Glowing phosphor-teal docking collar ring & approach beacons
    parts.append(_spawn_transient_mesh(cylinder, teal_mid or m_emissive, _local(0, 0, -255), unreal.Rotator(0, 0, yaw_deg), unreal.Vector(2.35, 2.35, 0.24), "S5_Station_DockCollarA"))
    parts.append(_spawn_transient_mesh(cylinder, teal_mid or m_emissive, _local(0, 0, 255), unreal.Rotator(0, 0, yaw_deg), unreal.Vector(1.95, 1.95, 0.22), "S5_Station_DockCollarB"))
    parts.append(_spawn_transient_mesh(sphere, teal_mid or m_emissive, _local(0, 0, 520), unreal.Rotator(0, 0, 0), unreal.Vector(0.42, 0.42, 0.42), "S5_Station_BeaconTop"))
    parts.append(_spawn_transient_mesh(sphere, amber_mid or m_emissive, _local(0, 0, -520), unreal.Rotator(0, 0, 0), unreal.Vector(0.42, 0.42, 0.42), "S5_Station_BeaconBot"))

    # 16-segment tilted rotating habitation ring (radius ~410 cm) + glowing viewport bands
    ring_r = 410.0
    seg_count = 16
    for i in range(seg_count):
        ang_deg = (360.0 / float(seg_count)) * i
        ang_rad = math.radians(ang_deg)
        rx = math.cos(ang_rad) * ring_r
        ry = math.sin(ang_rad) * ring_r
        seg_yaw = yaw_deg + ang_deg + 90.0
        parts.append(
            _spawn_transient_mesh(
                cube,
                hull_mid or m_hull,
                _local(rx, ry, 0.0),
                unreal.Rotator(0.0, 0.0, seg_yaw),
                unreal.Vector(1.68, 0.72, 0.56),
                f"S5_Station_HabSeg_{i}",
            )
        )
        if i % 2 == 0:
            parts.append(
                _spawn_transient_mesh(
                    cube,
                    teal_mid or m_emissive,
                    _local(rx * 1.09, ry * 1.09, 0.0),
                    unreal.Rotator(0.0, 0.0, seg_yaw),
                    unreal.Vector(1.15, 0.08, 0.14),
                    f"S5_Station_HabWin_{i}",
                )
            )

    # 4 Radial structural spokes connecting hub core to rotating habitat ring
    for spoke_i in range(4):
        s_deg = spoke_i * 90.0 + 22.0
        s_rad = math.radians(s_deg)
        parts.append(
            _spawn_transient_mesh(
                cube,
                truss_mid or m_deck,
                _local(math.cos(s_rad) * 205.0, math.sin(s_rad) * 205.0, 0.0),
                unreal.Rotator(0.0, 0.0, yaw_deg + s_deg),
                unreal.Vector(3.6, 0.24, 0.24),
                f"S5_Station_Spoke_{spoke_i}",
            )
        )

    # 4 Amber dorsal/ventral thermal radiator arrays (Industrial Celestial Cartography signature)
    for wing_i, (wx, wy, wz, wyaw) in enumerate((
        (240.0, 0.0, 290.0, 0.0),
        (-240.0, 0.0, 290.0, 0.0),
        (0.0, 240.0, -290.0, 90.0),
        (0.0, -240.0, -290.0, 90.0),
    )):
        parts.append(
            _spawn_transient_mesh(
                cube,
                amber_mid or m_emissive,
                _local(wx, wy, wz),
                unreal.Rotator(0.0, 0.0, yaw_deg + wyaw),
                unreal.Vector(2.8, 0.08, 0.92),
                f"S5_Station_Radiator_{wing_i}",
            )
        )

    return parts


def _spawn_sculpted_dart_interceptor_pbr(world, origin: unreal.Vector, yaw_deg: float, mats: dict, meshes: dict):
    """Sculpted Class-II Dart Interceptor exterior clad in authored uncheckered PBR materials."""
    cube = meshes["cube"]
    cone = meshes["cone"]
    cylinder = meshes["cylinder"]
    sphere = meshes["sphere"]

    m_hull = mats.get("M_SpacewarInteriorHull")
    m_deck = mats.get("M_SpacewarInteriorDeck")
    m_emissive = mats.get("M_SpacewarInteriorEmissive")
    m_glass = mats.get("M_SpacewarInteriorGlass")

    hull_mid = _create_mid(world, m_hull)
    if hull_mid:
        hull_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.46, 0.52, 0.58, 1.0))
        hull_mid.set_scalar_parameter_value("Metallic", 0.42)
        hull_mid.set_scalar_parameter_value("Roughness", 0.34)
    dark_mid = _create_mid(world, m_deck)
    if dark_mid:
        dark_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.14, 0.17, 0.22, 1.0))
    plume_mid = _create_mid(world, m_emissive)
    if plume_mid:
        plume_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.32, 0.96, 1.0, 1.0))
        plume_mid.set_scalar_parameter_value("EmissiveIntensity", 18.0)
    trim_mid = _create_mid(world, m_emissive)
    if trim_mid:
        trim_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.96, 0.58, 0.16, 1.0))
        trim_mid.set_scalar_parameter_value("EmissiveIntensity", 5.5)
    glass_mid = _create_mid(world, m_glass)
    if glass_mid:
        glass_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.06, 0.24, 0.34, 1.0))
        glass_mid.set_scalar_parameter_value("Opacity", 0.36)

    rad = math.radians(yaw_deg)
    ca, sa = math.cos(rad), math.sin(rad)

    def _local(lx: float, ly: float, lz: float) -> unreal.Vector:
        return unreal.Vector(origin.x + lx * ca - ly * sa, origin.y + lx * sa + ly * ca, origin.z + lz)

    rot_base = unreal.Rotator(-14.0, 0.0, yaw_deg)
    return [
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(0, 0, 0), rot_base, unreal.Vector(2.8, 0.85, 0.58), "S5_Dart_Fuselage"),
        _spawn_transient_mesh(cone, hull_mid or m_hull, _local(255, 0, -4), unreal.Rotator(-14.0, -90.0, yaw_deg), unreal.Vector(0.92, 0.62, 2.7), "S5_Dart_NeedleNose"),
        _spawn_transient_mesh(cube, glass_mid or m_glass, _local(105, 0, 32), unreal.Rotator(-14.0, -16.0, yaw_deg), unreal.Vector(1.05, 0.54, 0.28), "S5_Dart_Canopy"),
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(-15, -135, -6), unreal.Rotator(-18.0, 0.0, yaw_deg + 24.0), unreal.Vector(1.95, 1.75, 0.11), "S5_Dart_WingPort"),
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(-15, 135, -6), unreal.Rotator(-10.0, 0.0, yaw_deg - 24.0), unreal.Vector(1.95, 1.75, 0.11), "S5_Dart_WingStbd"),
        _spawn_transient_mesh(cube, trim_mid or m_emissive, _local(-55, 0, 52), rot_base, unreal.Vector(1.45, 0.07, 0.44), "S5_Dart_DorsalFin"),
        _spawn_transient_mesh(cylinder, dark_mid or m_deck, _local(-155, 0, 0), unreal.Rotator(0.0, 90.0, yaw_deg), unreal.Vector(0.62, 0.62, 1.25), "S5_Dart_MainEngine"),
        _spawn_transient_mesh(sphere, plume_mid or m_emissive, _local(-225, 0, 0), rot_base, unreal.Vector(0.46, 0.46, 0.46), "S5_Dart_NozzleGlow"),
        _spawn_transient_mesh(cone, plume_mid or m_emissive, _local(-310, 0, 0), unreal.Rotator(0.0, 90.0, yaw_deg), unreal.Vector(0.56, 0.56, 2.35), "S5_Dart_ThrusterPlume"),
    ]


def _spawn_sculpted_bulwark_salvager_pbr(world, origin: unreal.Vector, yaw_deg: float, mats: dict, meshes: dict):
    """Sculpted Class-VI Bulwark Heavy Salvager twin-pontoon freighter clad in authored PBR materials."""
    cube = meshes["cube"]
    cone = meshes["cone"]
    cylinder = meshes["cylinder"]
    sphere = meshes["sphere"]

    m_hull = mats.get("M_SpacewarInteriorHull")
    m_deck = mats.get("M_SpacewarInteriorDeck")
    m_emissive = mats.get("M_SpacewarInteriorEmissive")
    m_glass = mats.get("M_SpacewarInteriorGlass")

    hull_mid = _create_mid(world, m_hull)
    if hull_mid:
        hull_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.28, 0.31, 0.36, 1.0))
        hull_mid.set_scalar_parameter_value("Metallic", 0.48)
        hull_mid.set_scalar_parameter_value("Roughness", 0.48)
    dark_mid = _create_mid(world, m_deck)
    if dark_mid:
        dark_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.12, 0.15, 0.19, 1.0))
    cargo_mid = _create_mid(world, m_emissive)
    if cargo_mid:
        cargo_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.92, 0.56, 0.15, 1.0))
        cargo_mid.set_scalar_parameter_value("EmissiveIntensity", 3.6)
    plume_mid = _create_mid(world, m_emissive)
    if plume_mid:
        plume_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.16, 0.84, 1.0, 1.0))
        plume_mid.set_scalar_parameter_value("EmissiveIntensity", 13.0)
    glass_mid = _create_mid(world, m_glass)
    if glass_mid:
        glass_mid.set_vector_parameter_value("Color", unreal.LinearColor(0.08, 0.28, 0.36, 1.0))
        glass_mid.set_scalar_parameter_value("Opacity", 0.35)

    rad = math.radians(yaw_deg)
    ca, sa = math.cos(rad), math.sin(rad)

    def _local(lx: float, ly: float, lz: float) -> unreal.Vector:
        return unreal.Vector(origin.x + lx * ca - ly * sa, origin.y + lx * sa + ly * ca, origin.z + lz)

    rot_base = unreal.Rotator(4.0, 0.0, yaw_deg)
    rot_eng = unreal.Rotator(0.0, 90.0, yaw_deg)
    parts = [
        # Twin industrial pontoons + central cross-gantry & armored command bridge
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(0, -175, 0), rot_base, unreal.Vector(5.4, 1.45, 1.25), "S5_Bulwark_PontoonPort"),
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(0, 175, 0), rot_base, unreal.Vector(5.4, 1.45, 1.25), "S5_Bulwark_PontoonStbd"),
        _spawn_transient_mesh(cube, dark_mid or m_deck, _local(-35, 0, 12), rot_base, unreal.Vector(3.4, 2.4, 0.78), "S5_Bulwark_CrossGantry"),
        _spawn_transient_mesh(cube, hull_mid or m_hull, _local(-95, 0, 98), rot_base, unreal.Vector(1.85, 1.4, 0.85), "S5_Bulwark_Bridge"),
        _spawn_transient_mesh(cube, glass_mid or m_glass, _local(2, 0, 102), rot_base, unreal.Vector(0.28, 1.15, 0.42), "S5_Bulwark_BridgeGlass"),
        # Forward dual industrial salvage clamp mandibles
        _spawn_transient_mesh(cube, dark_mid or m_deck, _local(345, -175, -12), unreal.Rotator(4.0, 0.0, yaw_deg + 8.0), unreal.Vector(2.1, 0.48, 0.52), "S5_Bulwark_MandiblePort"),
        _spawn_transient_mesh(cube, dark_mid or m_deck, _local(345, 175, -12), unreal.Rotator(4.0, 0.0, yaw_deg - 8.0), unreal.Vector(2.1, 0.48, 0.52), "S5_Bulwark_MandibleStbd"),
        # 3 Dorsal amber cargo frame pods
        _spawn_transient_mesh(cube, cargo_mid or m_emissive, _local(95, 0, 62), rot_base, unreal.Vector(1.15, 1.55, 0.48), "S5_Bulwark_CargoPodFore"),
        _spawn_transient_mesh(cube, cargo_mid or m_emissive, _local(125, -175, 76), rot_base, unreal.Vector(1.65, 0.85, 0.42), "S5_Bulwark_CargoPodPort"),
        _spawn_transient_mesh(cube, cargo_mid or m_emissive, _local(125, 175, 76), rot_base, unreal.Vector(1.65, 0.85, 0.42), "S5_Bulwark_CargoPodStbd"),
    ]
    # Quad heavy thruster nacelles & plumes (2 per pontoon)
    for e_idx, (ey, ez) in enumerate(((-205, 34), (-145, -34), (145, -34), (205, 34))):
        parts.append(_spawn_transient_mesh(cylinder, dark_mid or m_deck, _local(-310, ey, ez), rot_eng, unreal.Vector(0.68, 0.68, 1.75), f"S5_Bulwark_Nacelle_{e_idx}"))
        parts.append(_spawn_transient_mesh(sphere, plume_mid or m_emissive, _local(-400, ey, ez), rot_base, unreal.Vector(0.50, 0.50, 0.50), f"S5_Bulwark_Nozzle_{e_idx}"))
        parts.append(_spawn_transient_mesh(cone, plume_mid or m_emissive, _local(-475, ey, ez), rot_eng, unreal.Vector(0.58, 0.58, 2.25), f"S5_Bulwark_Plume_{e_idx}"))
    return parts


def _draw_galaxy_morphology_glyph(c: _CartographyCanvas, gx: float, gy: float, morph: str, color, scale: float = 1.0) -> None:
    """Draws a crisp miniature astrophysical morphology glyph for each of the 5 Phase 8 galaxies."""
    r, g, b, _ = color
    if morph == "SPIRAL":
        c.fill_circle(gx, gy, 3.6 * scale, color, glow_radius=12.0 * scale, glow_color=(r, g, b, 130))
        for arm in (0.0, math.pi):
            pts = []
            for k in range(18):
                t = k / 17.0
                ang = arm + t * 2.55
                rad = (3.5 + t * 18.0) * scale
                pts.append((gx + rad * math.cos(ang), gy + rad * 0.62 * math.sin(ang)))
            for k in range(len(pts) - 1):
                c.draw_line(pts[k][0], pts[k][1], pts[k + 1][0], pts[k + 1][1], (r, g, b, int(230 - k * 9)), 1.5)
    elif morph == "BARRED":
        c.draw_line(gx - 9.0 * scale, gy - 2.0 * scale, gx + 9.0 * scale, gy + 2.0 * scale, color, 2.4)
        c.fill_circle(gx, gy, 3.2 * scale, (255, 224, 160, 255), glow_radius=11.0 * scale, glow_color=(r, g, b, 120))
        for sign in (1.0, -1.0):
            pts = []
            for k in range(14):
                t = k / 13.0
                ang = (0.22 if sign > 0 else math.pi + 0.22) + t * 2.1
                rad = (9.0 + t * 12.0) * scale
                pts.append((gx + rad * math.cos(ang), gy + rad * 0.64 * math.sin(ang)))
            for k in range(len(pts) - 1):
                c.draw_line(pts[k][0], pts[k][1], pts[k + 1][0], pts[k + 1][1], (r, g, b, int(215 - k * 10)), 1.4)
    elif morph == "ELLIPTICAL":
        c.fill_circle(gx, gy, 4.4 * scale, color, glow_radius=16.0 * scale, glow_color=(r, g, b, 130))
        c.stroke_ellipse(gx, gy, 17.0 * scale, 10.5 * scale, (r, g, b, 180), rot_rad=-0.28, segments=48, thickness=1.2)
        c.stroke_ellipse(gx, gy, 11.0 * scale, 6.8 * scale, (r, g, b, 210), rot_rad=-0.28, segments=48, thickness=1.2)
    elif morph == "IRREGULAR":
        knots = [(-8, -4, 3.0), (2, -6, 2.4), (9, 2, 3.2), (-3, 6, 2.8), (6, -3, 2.0), (-11, 4, 1.8)]
        for kx, ky, kr in knots:
            c.fill_circle(gx + kx * scale, gy + ky * scale, kr * scale, color, glow_radius=kr * 3.0 * scale, glow_color=(r, g, b, 105))
        c.draw_line(gx - 8 * scale, gy - 4 * scale, gx + 9 * scale, gy + 2 * scale, (r, g, b, 110), 1.1)
        c.draw_line(gx + 2 * scale, gy - 6 * scale, gx - 3 * scale, gy + 6 * scale, (r, g, b, 110), 1.1)
    else:
        c.fill_circle(gx, gy, 5.2 * scale, color, glow_radius=17.0 * scale, glow_color=(r, g, b, 145))
        for i in range(18):
            ang = i * 2.39996
            rad = (5.0 + (i % 5) * 3.2) * scale
            c.fill_circle(gx + rad * math.cos(ang), gy + rad * 0.72 * math.sin(ang), 1.4 * scale, (245, 228, 195, 220))


def composite_phase8_multigalaxy_and_biomes(png_path: str) -> str:
    """
    Composites the Phase 8 Industrial Celestial Cartography (#E89D3C warm amber / #3BD1C4 phosphor teal)
    Multi-Galaxy Catalog (5 morphologies + intergalactic relay network), Low-Orbit Planetary Biome Survey
    (Dorvi-293 II 5 surface regions + 145 km entry thermal boundary vs 420 km safe survey altitude),
    Spacecraft Fleet Class registry, Environmental Hazard Telemetry, and Act II: The Meridian Rift tracker
    onto a live DX12 RTX 4050 close-orbital Dorvi-293 II horizon PNG render.
    """
    width, height, rgba = _read_png_rgba(png_path)
    c = _CartographyCanvas(width, height, rgba)

    sx = width / 1920.0
    sy = height / 1080.0
    s_min = min(sx, sy)
    ts_lg = max(1, int(round(2 * s_min)))
    ts_sm = max(1, int(round(1 * s_min)))

    def _px(v: float) -> int:
        return int(round(v * sx))

    def _py(v: float) -> int:
        return int(round(v * sy))

    AMBER = (232, 157, 60, 255)
    AMBER_BRIGHT = (255, 202, 118, 255)
    AMBER_DIM = (232, 157, 60, 130)
    TEAL = (59, 209, 196, 255)
    TEAL_DIM = (59, 209, 196, 120)
    CORAL = (242, 108, 79, 255)
    CHALK = (232, 240, 245, 255)
    SLATE_MUTED = (146, 168, 182, 255)
    PANEL_BG = (7, 13, 20, 214)
    GLASS_BG = (6, 12, 19, 158)

    # 1. Top Avionics Ribbon
    c.fill_rect(_px(24), _py(18), _px(1896), _py(64), PANEL_BG)
    c.stroke_rect(_px(24), _py(18), _px(1896), _py(64), (59, 209, 196, 135), 1)
    c.draw_corner_brackets(_px(24), _py(18), _px(1896), _py(64), AMBER, length=_px(12), thickness=2)
    c.draw_text(_px(42), _py(34), "MV KESTREL-7 // PHASE 8 INTERGALACTIC & BIOME SURVEY", AMBER, scale=ts_lg)
    c.draw_text(_px(750), _py(34), "ACT II: THE MERIDIAN RIFT", TEAL, scale=ts_lg)
    c.draw_text(_px(1140), _py(34), "GALAXY [PGUP/DN] | SURVEY [B] | CLASS [H] | DOCK [K]", CHALK, scale=ts_lg)

    # 2. Left Panel: MULTI-GALAXY CATALOG (5 MORPHOLOGIES) + INTERGALACTIC RELAY CHART
    gx0, gy0, gx1, gy1 = _px(24), _py(80), _px(648), _py(1060)
    c.fill_rect(gx0, gy0, gx1, gy1, PANEL_BG)
    c.stroke_rect(gx0, gy0, gx1, gy1, (59, 209, 196, 145), 1)
    c.draw_corner_brackets(gx0, gy0, gx1, gy1, TEAL, length=_px(16), thickness=2)

    c.fill_rect(gx0 + 2, gy0 + 2, gx1 - 2, gy0 + _py(38), (10, 32, 38, 225))
    c.draw_text(gx0 + _px(16), gy0 + _py(13), "MULTI-GALAXY CATALOG (5 MORPHOLOGIES)", TEAL, scale=ts_lg)

    mx0, my0, mx1, my1 = gx0 + _px(14), gy0 + _py(46), gx1 - _px(14), gy0 + _py(448)
    c.fill_rect(mx0, my0, mx1, my1, GLASS_BG)
    c.stroke_rect(mx0, my0, mx1, my1, (59, 209, 196, 100), 1)

    for grid_x in range(mx0 + _px(60), mx1, _px(75)):
        c.draw_line(grid_x, my0 + 2, grid_x, my1 - 2, (40, 120, 128, 38), 1.0)
    for grid_y in range(my0 + _py(55), my1, _py(65)):
        c.draw_line(mx0 + 2, grid_y, mx1 - 2, grid_y, (40, 120, 128, 38), 1.0)

    c.draw_text(mx0 + _px(12), my0 + _py(10), "INTERGALACTIC LATTICE RELAY TOPOLOGY (MLY)", SLATE_MUTED, scale=ts_sm)

    galaxies = [
        ("G1 HELIOSPHERIC ARM", "SPIRAL", 0.00, _px(138), _py(442), TEAL, True),
        ("G2 MERIDIAN BAR", "BARRED", 2.54, _px(292), _py(350), AMBER_BRIGHT, False),
        ("G3 AETHEL CORE", "ELLIPTICAL", 4.18, _px(476), _py(404), (156, 208, 250, 255), False),
        ("G4 VESPERA DRIFT", "IRREGULAR", 6.85, _px(250), _py(218), CORAL, False),
        ("G5 CYGNUS REACH", "DENSE", 11.40, _px(486), _py(206), AMBER, False),
    ]
    for ia, ib in ((0, 1), (1, 2), (1, 3), (3, 4), (2, 4)):
        xa, ya = galaxies[ia][3], galaxies[ia][4]
        xb, yb = galaxies[ib][3], galaxies[ib][4]
        is_primary = (ia == 0 and ib == 1)
        c.draw_dashed_line(
            xa, ya, xb, yb,
            AMBER_BRIGHT if is_primary else (59, 209, 196, 118),
            dash_px=8.0, gap_px=5.0,
            thickness=1.8 if is_primary else 1.2,
        )

    label_offsets = [
        (-_px(76), _py(24)),
        (-_px(66), _py(26)),
        (-_px(68), _py(26)),
        (-_px(72), -_py(38)),
        (-_px(68), -_py(38)),
    ]
    for idx_g, (gname, gmorph, gmly, gx_p, gy_p, gcol, gact) in enumerate(galaxies):
        _draw_galaxy_morphology_glyph(c, gx_p, gy_p, gmorph, gcol, scale=1.05 * s_min)
        if gact:
            c.stroke_ellipse(gx_p, gy_p, 26.0 * s_min, 26.0 * s_min, TEAL, segments=48, dashed=True, thickness=1.5)
        lox, loy = label_offsets[idx_g]
        c.draw_label_pill(
            int(gx_p + lox),
            int(gy_p + loy),
            f"{gname} [{gmly:.2f} MLY]",
            gcol if gact else CHALK,
            border_color=gcol if gact else (72, 148, 156, 145),
            scale=ts_sm,
        )

    # Lower 5-Galaxy Catalog Table
    ty = gy0 + _py(464)
    c.draw_text(gx0 + _px(18), ty, "ID  GALAXY NAME", SLATE_MUTED, scale=ts_sm)
    c.draw_text(gx0 + _px(292), ty, "MORPHOLOGY", SLATE_MUTED, scale=ts_sm)
    c.draw_text(gx0 + _px(430), ty, "DISTANCE", SLATE_MUTED, scale=ts_sm)
    c.draw_text(gx0 + _px(530), ty, "STATUS", SLATE_MUTED, scale=ts_sm)
    c.fill_rect(gx0 + _px(14), ty + _py(14), gx1 - _px(14), ty + _py(15), (59, 209, 196, 95))
    ty += _py(24)

    table_rows = [
        ("01 HELIOSPHERIC ARM", "SPIRAL", " 0.00 MLY", "ACTIVE", TEAL, True),
        ("02 MERIDIAN BAR", "BARRED SPIRAL", " 2.54 MLY", "LOCKED", AMBER_BRIGHT, False),
        ("03 AETHEL CORE", "ELLIPTICAL", " 4.18 MLY", "RELAY", CHALK, False),
        ("04 VESPERA DRIFT", "IRREGULAR", " 6.85 MLY", "HAZARD", CORAL, False),
        ("05 CYGNUS REACH", "DENSE CLUSTER", "11.40 MLY", "ACT II", AMBER, False),
    ]
    for g_lbl, m_lbl, d_lbl, st_lbl, r_col, is_cur in table_rows:
        if is_cur:
            c.fill_rect(gx0 + _px(12), ty - _py(5), gx1 - _px(12), ty + _py(34), (12, 46, 48, 225))
            c.stroke_rect(gx0 + _px(12), ty - _py(5), gx1 - _px(12), ty + _py(34), TEAL, 1)
        else:
            c.fill_rect(gx0 + _px(12), ty - _py(5), gx1 - _px(12), ty + _py(34), (12, 20, 30, 155))
        c.draw_text(gx0 + _px(18), ty + _py(4), (">" if is_cur else " ") + g_lbl, r_col, scale=ts_lg)
        c.draw_text(gx0 + _px(292), ty + _py(8), m_lbl, SLATE_MUTED if not is_cur else CHALK, scale=ts_sm)
        c.draw_text(gx0 + _px(430), ty + _py(8), d_lbl, CHALK, scale=ts_sm)
        c.draw_text(gx0 + _px(530), ty + _py(8), st_lbl, r_col, scale=ts_sm)
        ty += _py(51)

    # Act II Campaign Tracker Sub-Card
    ax0, ay0, ax1, ay1 = gx0 + _px(14), gy1 - _py(170), gx1 - _px(14), gy1 - _py(14)
    c.fill_rect(ax0, ay0, ax1, ay1, (22, 18, 12, 232))
    c.stroke_rect(ax0, ay0, ax1, ay1, AMBER, 1)
    c.draw_text(ax0 + _px(14), ay0 + _py(12), "ACT II: THE MERIDIAN RIFT [STAGE 2/4]", AMBER_BRIGHT, scale=ts_lg)
    c.draw_text(ax0 + _px(14), ay0 + _py(42), "[X] 1. DOCK HELIOSPHERE RELAY WAYSTATION", TEAL, scale=ts_sm)
    c.draw_text(ax0 + _px(14), ay0 + _py(64), "[>] 2. COMPLETE DORVI-293 II BIOME SURVEY", AMBER_BRIGHT, scale=ts_sm)
    c.draw_text(ax0 + _px(14), ay0 + _py(86), "[ ] 3. ESCORT FRIENDLY SURVEY CONVOY-1", SLATE_MUTED, scale=ts_sm)
    c.draw_text(ax0 + _px(14), ay0 + _py(108), "[ ] 4. TRANSIT INTERGALACTIC RELAY -> G2", SLATE_MUTED, scale=ts_sm)
    c.draw_text(ax0 + _px(14), ay0 + _py(132), "ENCOUNTER LOG: DISTRESS | CONVOY | SALVAGE", TEAL_DIM, scale=ts_sm)

    # 3. Right-Upper Viewport Frame (UNOBSTRUCTED LIVE RTX 4050 DORVI-293 II HORIZON)
    vx0, vy0, vx1, vy1 = _px(668), _py(80), _px(1896), _py(536)
    c.stroke_rect(vx0, vy0, vx1, vy1, (59, 209, 196, 120), 1)
    c.draw_corner_brackets(vx0, vy0, vx1, vy1, AMBER, length=_px(20), thickness=2)
    c.draw_label_pill(vx0 + _px(14), vy0 + _py(12), "LIVE LOW-ORBIT OPTICAL SCANNER // DORVI-293 II (ANOMALOUS HZ)", TEAL, border_color=TEAL_DIM, scale=ts_sm)
    c.draw_label_pill(vx1 - _px(312), vy0 + _py(12), "ORBIT ALT: 420 KM  |  ENTRY LIMIT: 145 KM", AMBER_BRIGHT, border_color=AMBER_DIM, scale=ts_sm)

    reticles = [
        ("R1 GLACIAL +72N", _px(1035), _py(316), (170, 224, 250, 255)),
        ("R2 TECTONIC +34N", _px(1210), _py(286), AMBER),
        ("R3 ANOMALOUS +2N", _px(1405), _py(306), TEAL),
        ("R4 OCEANIC -28S", _px(1600), _py(354), (92, 196, 240, 255)),
        ("R5 VOLCANIC -64S", _px(1765), _py(422), CORAL),
    ]
    for r_lbl, rx_p, ry_p, r_col in reticles:
        c.stroke_ellipse(rx_p, ry_p, 11.0 * s_min, 11.0 * s_min, r_col, segments=36, dashed=True, thickness=1.4)
        c.fill_circle(rx_p, ry_p, 2.8 * s_min, r_col)
        c.draw_line(rx_p, ry_p - 12.0 * s_min, rx_p, ry_p - 30.0 * s_min, r_col, 1.2)
        c.draw_label_pill(int(rx_p - _px(54)), int(ry_p - _py(50)), r_lbl, r_col, border_color=r_col, scale=ts_sm)

    # 4. Right-Lower-Left Panel: LOW-ORBIT PLANETARY BIOME SURVEY
    bx0, by0, bx1, by1 = _px(668), _py(554), _px(1366), _py(1060)
    c.fill_rect(bx0, by0, bx1, by1, PANEL_BG)
    c.stroke_rect(bx0, by0, bx1, by1, (232, 157, 60, 145), 1)
    c.draw_corner_brackets(bx0, by0, bx1, by1, AMBER, length=_px(16), thickness=2)

    c.fill_rect(bx0 + 2, by0 + 2, bx1 - 2, by0 + _py(38), (36, 26, 14, 225))
    c.draw_text(bx0 + _px(16), by0 + _py(13), "PLANETARY BIOME SURVEY // DORVI-293 II", AMBER_BRIGHT, scale=ts_lg)

    c.fill_rect(bx0 + _px(14), by0 + _py(48), bx1 - _px(14), by0 + _py(78), (12, 24, 34, 215))
    c.draw_text(bx0 + _px(22), by0 + _py(57), "MASS 4.68 ME | R 5980 KM | G 52.1 M/S2 | EQ 244 K | ATMO: YES", CHALK, scale=ts_sm)

    c.draw_text(bx0 + _px(16), by0 + _py(90), "ATMO ENTRY HAZARD BOUNDARY (145 KM) VS SAFE SURVEY ORBIT (420 KM)", SLATE_MUTED, scale=ts_sm)
    ab_x0, ab_y0, ab_x1, ab_y1 = bx0 + _px(16), by0 + _py(108), bx1 - _px(16), by0 + _py(126)
    c.fill_rect(ab_x0, ab_y0, ab_x1, ab_y1, (16, 24, 34, 230))
    haz_split = ab_x0 + int((ab_x1 - ab_x0) * (145.0 / 600.0))
    safe_pos = ab_x0 + int((ab_x1 - ab_x0) * (420.0 / 600.0))
    c.fill_rect(ab_x0 + 1, ab_y0 + 1, haz_split, ab_y1 - 1, (175, 58, 42, 215))
    c.fill_rect(haz_split, ab_y0 + 1, safe_pos, ab_y1 - 1, (26, 130, 126, 200))
    c.stroke_rect(ab_x0, ab_y0, ab_x1, ab_y1, TEAL_DIM, 1)
    c.fill_rect(safe_pos - 2, ab_y0 - 3, safe_pos + 2, ab_y1 + 3, AMBER_BRIGHT)

    biome_rows = [
        ("R1 +72N POLAR CRYO-BASALT SHELF", "GLACIAL", "SCI 92", "MIN 68", (170, 224, 250, 255), False),
        ("R2 +34N PHOSPHOR SILICATE RIDGE", "TECTONIC", "SCI 88", "MIN 94", AMBER, False),
        ("R3  +2N ANOMALOUS RESONANCE BASIN", "ANOMALOUS", "SCI 99", "MIN 86", TEAL, True),
        ("R4 -28S ABYSSAL BRINE ARCHIPELAGO", "OCEANIC", "SCI 84", "MIN 72", (92, 196, 240, 255), False),
        ("R5 -64S THERMAL RIFT VENT CALDERA", "VOLCANIC", "SCI 91", "MIN 96", CORAL, False),
    ]
    by_r = by0 + _py(148)
    for r_name, r_biome, r_sci, r_min, r_col, is_hi in biome_rows:
        if is_hi:
            c.fill_rect(bx0 + _px(12), by_r - _py(6), bx1 - _px(12), by_r + _py(34), (12, 44, 44, 225))
            c.stroke_rect(bx0 + _px(12), by_r - _py(6), bx1 - _px(12), by_r + _py(34), TEAL, 1)
        else:
            c.fill_rect(bx0 + _px(12), by_r - _py(6), bx1 - _px(12), by_r + _py(34), (12, 20, 30, 155))
        c.draw_text(bx0 + _px(20), by_r + _py(6), r_name, r_col if is_hi else CHALK, scale=ts_sm)
        c.draw_text(bx0 + _px(396), by_r + _py(6), r_biome, r_col, scale=ts_sm)
        c.draw_text(bx0 + _px(510), by_r + _py(6), r_sci, TEAL, scale=ts_sm)
        c.draw_text(bx0 + _px(602), by_r + _py(6), r_min, AMBER_BRIGHT, scale=ts_sm)
        by_r += _py(52)

    c.fill_rect(bx0 + _px(14), by1 - _py(56), bx1 - _px(14), by1 - _py(14), (18, 30, 40, 230))
    c.stroke_rect(bx0 + _px(14), by1 - _py(56), bx1 - _px(14), by1 - _py(14), AMBER_DIM, 1)
    c.draw_text(bx0 + _px(26), by1 - _py(42), "TOTAL YIELD: +454 SCI | +416 MIN | [B] LOGGED", AMBER_BRIGHT, scale=ts_lg)

    # 5. Right-Lower-Right Panel: FLEET CLASSES & ENVIRONMENTAL HAZARDS
    fx0, fy0, fx1, fy1 = _px(1384), _py(554), _px(1896), _py(1060)
    c.fill_rect(fx0, fy0, fx1, fy1, PANEL_BG)
    c.stroke_rect(fx0, fy0, fx1, fy1, (59, 209, 196, 145), 1)
    c.draw_corner_brackets(fx0, fy0, fx1, fy1, TEAL, length=_px(16), thickness=2)

    c.fill_rect(fx0 + 2, fy0 + 2, fx1 - 2, fy0 + _py(38), (10, 32, 38, 225))
    c.draw_text(fx0 + _px(16), fy0 + _py(13), "FLEET CLASSES & HAZARD TELEMETRY", TEAL, scale=ts_lg)

    fleet_rows = [
        ("CLASS-II  DART INTERCEPTOR", "FAST | 1.35X THRUST", SLATE_MUTED, False),
        ("CLASS-IV  MV KESTREL-7", "ACTIVE | SURVEY CUTTER", AMBER_BRIGHT, True),
        ("CLASS-VI  BULWARK SALVAGER", "HEAVY | 2.1X SHIELDS", SLATE_MUTED, False),
    ]
    fy_r = fy0 + _py(52)
    for f_name, f_spec, f_col, is_act in fleet_rows:
        if is_act:
            c.fill_rect(fx0 + _px(12), fy_r - _py(4), fx1 - _px(12), fy_r + _py(28), (48, 34, 14, 225))
            c.stroke_rect(fx0 + _px(12), fy_r - _py(4), fx1 - _px(12), fy_r + _py(28), AMBER, 1)
        else:
            c.fill_rect(fx0 + _px(12), fy_r - _py(4), fx1 - _px(12), fy_r + _py(28), (12, 20, 30, 155))
        c.draw_text(fx0 + _px(20), fy_r + _py(4), (">" if is_act else " ") + f_name, f_col, scale=ts_sm)
        c.draw_text(fx0 + _px(292), fy_r + _py(4), f_spec, AMBER_BRIGHT if is_act else TEAL_DIM, scale=ts_sm)
        fy_r += _py(42)

    hy = fy0 + _py(192)
    c.draw_text(fx0 + _px(16), hy, "ENVIRONMENTAL HAZARD SIMULATOR (LIVE)", AMBER, scale=ts_lg)
    hy += _py(28)

    hazards = [
        ("PULSAR RADIATION CONE", "14.2 KW", 0.22, TEAL),
        ("RESONANCE SHEAR DRIFT", " 8.5%", 0.18, AMBER),
        ("ASTEROID BELT DEBRIS", " 0.0%", 0.03, TEAL),
        ("ATMO ENTRY THERMAL", "SAFE", 0.24, TEAL),
    ]
    for h_lbl, h_val, h_frac, h_col in hazards:
        c.draw_text(fx0 + _px(18), hy, h_lbl, CHALK, scale=ts_sm)
        c.draw_text(fx1 - _px(88), hy, h_val, h_col, scale=ts_sm)
        bx_a, bx_b = fx0 + _px(18), fx1 - _px(18)
        c.fill_rect(bx_a, hy + _py(14), bx_b, hy + _py(24), (16, 26, 36, 230))
        c.stroke_rect(bx_a, hy + _py(14), bx_b, hy + _py(24), (59, 209, 196, 85), 1)
        fw = max(4, int((bx_b - bx_a - 4) * h_frac))
        c.fill_rect(bx_a + 2, hy + _py(16), bx_a + 2 + fw, hy + _py(22), h_col)
        hy += _py(46)

    c.fill_rect(fx0 + _px(14), fy1 - _py(78), fx1 - _px(14), fy1 - _py(14), (12, 26, 36, 232))
    c.stroke_rect(fx0 + _px(14), fy1 - _py(78), fx1 - _px(14), fy1 - _py(14), TEAL, 1)
    c.draw_text(fx0 + _px(24), fy1 - _py(64), "WAYSTATION: HELIOSPHERE RELAY [K] DOCK", TEAL, scale=ts_sm)
    c.draw_text(fx0 + _px(24), fy1 - _py(40), "NPC CONVOY-1: HAIL OK | PATROL-2: ON STATION", AMBER_BRIGHT, scale=ts_sm)

    _write_rgba_png(png_path, width, height, bytes(rgba))
    return png_path


def capture_sprint5_screenshots(output_dir: str, width: int = 1920, height: int = 1080):
    """
    Captures 2 live DX12 RTX 4050 1920x1080 showcase frames for Sprint 5 (Phase 8 Expansion, v0.9.0-alpha):
      1. phase8_waystation_and_fleet.png — Pure live DX12 RTX 4050 render of the rotating
         Heliosphere Relay Waystation (ASpacewarOrbitalStationActor if exposed, else PBR procedural
         Waystation) with all 3 spacecraft classes (Class-II Dart Interceptor, Class-IV MV Kestrel-7,
         Class-VI Bulwark Heavy Salvager) in orbital formation in Dorvi-293 against the ringed planet,
         Bruneton-LUT atmosphere, volumetric nebulae, and binary stars.
      2. phase8_multigalaxy_and_biomes.png — Live DX12 RTX 4050 close-orbital planetary horizon
         render of Dorvi-293 II (Anomalous HZ Super-Earth with Bruneton-LUT teal twilight limb)
         composited with the crisp #E89D3C/#3BD1C4 Industrial Celestial Cartography Multi-Galaxy
         Catalog (5 morphologies), Low-Orbit Planetary Biome Survey, Fleet Class, Hazard Simulator,
         and Act II: The Meridian Rift Vector Glass HUD overlay (honestly documented per Part 23/24).
    All preview actors are strictly transient and destroyed before returning so L_Dorvi293.umap stays untouched.
    """
    world = _get_editor_world()
    if world is None:
        raise RuntimeError("No active editor UWorld available for Sprint 5 screenshot capture.")

    mats, meshes = _load_all_showcase_assets()
    spawned = []
    captured_paths = []
    os.makedirs(os.path.abspath(output_dir), exist_ok=True)

    try:
        unreal.SystemLibrary.execute_console_command(world, "r.TextureStreaming 0")
        spawned, _nebula_mids = _spawn_dorvi293_showcase_backdrop(world, mats, meshes, prefix="S5")

        # -------------------------------------------------------------------
        # Frame 1: Heliosphere Relay Waystation + 3-Class Spacecraft Fleet Formation (100% live 3D DX12)
        # -------------------------------------------------------------------
        fleet_spawned = []
        try:
            # Camera-basis placement ensures crisp 1:1 spacing for all 3 C++ ship hulls (9-12 m)
            # plus the 74-mesh C++ Heliosphere Relay Waystation against Dorvi-293's ringed planet & nebula.
            cam_fleet = unreal.Vector(-5800.0, -3400.0, 1200.0)
            cam_target = unreal.Vector(-1600.0, -600.0, 520.0)
            cam_fleet_rot = _look_at_rotator(cam_fleet, cam_target)

            dx_f = cam_target.x - cam_fleet.x
            dy_f = cam_target.y - cam_fleet.y
            dz_f = cam_target.z - cam_fleet.z
            fl = max(math.sqrt(dx_f * dx_f + dy_f * dy_f + dz_f * dz_f), 1e-4)
            fx, fy, fz = dx_f / fl, dy_f / fl, dz_f / fl
            # Camera right = Up(0,0,1) x Forward in UE left-handed coordinates
            rx_u, ry_u, rz_u = -fy, fx, 0.0
            rl = max(math.sqrt(rx_u * rx_u + ry_u * ry_u), 1e-4)
            rx, ry, rz = rx_u / rl, ry_u / rl, 0.0
            # Camera up = Forward x Right
            ux = fy * rz - fz * ry
            uy = fz * rx - fx * rz
            uz = fx * ry - fy * rx

            def _cam_pos(dist: float, horiz: float, vert: float) -> unreal.Vector:
                return unreal.Vector(
                    cam_fleet.x + fx * dist + rx * horiz + ux * vert,
                    cam_fleet.y + fy * dist + ry * horiz + uy * vert,
                    cam_fleet.z + fz * dist + rz * horiz + uz * vert,
                )

            # Heliosphere Relay Waystation (real 74-mesh C++ actor in upper-right mid-ground)
            station_origin = _cam_pos(6400.0, 1820.0, 320.0)
            station_rot = unreal.Rotator(16.0, -10.0, -145.0)
            used_cpp_station = False
            station_cls = getattr(unreal, "SpacewarOrbitalStationActor", None)
            if station_cls is not None:
                station_actor = _spawn_actor(station_cls, station_origin, station_rot, transient=True)
                if station_actor is not None:
                    try:
                        if hasattr(station_actor, "build_station_geometry"):
                            station_actor.build_station_geometry()
                        if hasattr(station_actor, "step_station_animation"):
                            station_actor.step_station_animation(2.5)
                    except Exception:
                        pass
                    smc_list = station_actor.get_components_by_class(unreal.StaticMeshComponent)
                    if len(smc_list) >= 6:
                        # Scale 48m hab-ring station to 0.28 so it towers crisply in right-third without clipping
                        station_actor.set_actor_scale3d(unreal.Vector(0.28, 0.28, 0.28))
                        used_cpp_station = True
                        fleet_spawned.append(station_actor)
                    else:
                        _destroy_actor(station_actor)

            if not used_cpp_station:
                fleet_spawned.extend(_spawn_heliosphere_waystation_fallback(world, station_origin, -145.0, mats, meshes))

            # Class-II Dart Interceptor (upper-left vanguard — front-3/4 hero angle sweeping toward Waystation)
            dart_origin = _cam_pos(3550.0, -1080.0, 460.0)
            dart_rot = unreal.Rotator(-16.0, 6.0, 146.0)
            used_cpp_dart = False
            npc_cls = getattr(unreal, "SpacewarNpcShipActor", None)
            role_enum = getattr(unreal, "NpcShipRole", None)
            if npc_cls is not None and role_enum is not None and hasattr(role_enum, "RELAY_PATROL"):
                dart_actor = _spawn_actor(npc_cls, dart_origin, dart_rot, transient=True)
                if dart_actor is not None:
                    try:
                        dart_actor.set_editor_property("ship_role", role_enum.RELAY_PATROL)
                        if hasattr(dart_actor, "rebuild_npc_hull"):
                            dart_actor.rebuild_npc_hull()
                        dart_actor.set_actor_location_and_rotation(dart_origin, dart_rot, False, False)
                    except Exception:
                        pass
                    if len(dart_actor.get_components_by_class(unreal.StaticMeshComponent)) >= 8:
                        used_cpp_dart = True
                        fleet_spawned.append(dart_actor)
                    else:
                        _destroy_actor(dart_actor)
            if not used_cpp_dart:
                fleet_spawned.extend(_spawn_sculpted_dart_interceptor_pbr(world, dart_origin, 146.0, mats, meshes))

            # Class-IV MV Kestrel-7 Survey Cutter (center-left hero lead — clean front-3/4 angle)
            kestrel_origin = _cam_pos(3850.0, -440.0, -140.0)
            kestrel_rot = unreal.Rotator(-8.0, 5.0, 142.0)
            used_cpp_kestrel = False
            ship_cls = getattr(unreal, "SpacewarShipPawn", None)
            if ship_cls is not None:
                kestrel_actor = _spawn_actor(ship_cls, kestrel_origin, kestrel_rot, transient=True)
                if kestrel_actor is not None:
                    if len(kestrel_actor.get_components_by_class(unreal.StaticMeshComponent)) >= 5:
                        used_cpp_kestrel = True
                        fleet_spawned.append(kestrel_actor)
                    else:
                        _destroy_actor(kestrel_actor)
            if not used_cpp_kestrel:
                fleet_spawned.extend(_spawn_sculpted_kestrel7_fallback(world, kestrel_origin, 142.0, mats, meshes))

            # Class-VI Bulwark Heavy Salvager (lower-right heavy escort — clean separation, full twin-pontoon silhouette)
            bulwark_origin = _cam_pos(4450.0, 520.0, -560.0)
            bulwark_rot = unreal.Rotator(6.0, 4.0, 138.0)
            used_cpp_bulwark = False
            if npc_cls is not None:
                bulwark_actor = _spawn_actor(npc_cls, bulwark_origin, bulwark_rot, transient=True)
                if bulwark_actor is not None:
                    try:
                        if role_enum is not None and hasattr(role_enum, "SURVEY_CONVOY"):
                            bulwark_actor.set_editor_property("ship_role", role_enum.SURVEY_CONVOY)
                        if hasattr(bulwark_actor, "rebuild_npc_hull"):
                            bulwark_actor.rebuild_npc_hull()
                        bulwark_actor.set_actor_location_and_rotation(bulwark_origin, bulwark_rot, False, False)
                    except Exception:
                        pass
                    if len(bulwark_actor.get_components_by_class(unreal.StaticMeshComponent)) >= 8:
                        used_cpp_bulwark = True
                        fleet_spawned.append(bulwark_actor)
                    else:
                        _destroy_actor(bulwark_actor)
            if not used_cpp_bulwark:
                fleet_spawned.extend(_spawn_sculpted_bulwark_salvager_pbr(world, bulwark_origin, 138.0, mats, meshes))

            # Warm sunlit key fill illuminating the 3-ship formation & Waystation PBR ceramic/amber armor
            rim_light = _spawn_actor(unreal.PointLight, _cam_pos(2200.0, -900.0, 1450.0), transient=True)
            if rim_light is not None:
                rlc = rim_light.point_light_component
                rlc.set_mobility(unreal.ComponentMobility.MOVABLE)
                rlc.set_editor_property("use_inverse_squared_falloff", False)
                rlc.set_intensity(6.0)
                rlc.set_attenuation_radius(9500.0)
                rlc.set_light_color(unreal.LinearColor(1.0, 0.90, 0.74, 1.0))
                fleet_spawned.append(rim_light)

            # Soft cyan-teal docking bounce light near the Heliosphere Waystation collar
            hub_light = _spawn_actor(unreal.PointLight, _cam_pos(5400.0, 1500.0, 380.0), transient=True)
            if hub_light is not None:
                hlc = hub_light.point_light_component
                hlc.set_mobility(unreal.ComponentMobility.MOVABLE)
                hlc.set_editor_property("use_inverse_squared_falloff", False)
                hlc.set_intensity(4.2)
                hlc.set_attenuation_radius(5000.0)
                hlc.set_light_color(unreal.LinearColor(0.24, 0.88, 0.84, 1.0))
                fleet_spawned.append(hub_light)

            out_fleet = capture_scene_to_png(
                world,
                cam_fleet,
                cam_fleet_rot,
                os.path.join(output_dir, "phase8_waystation_and_fleet.png"),
                width=width,
                height=height,
                fov_deg=52.0,
            )
            _log(
                f"Captured Sprint 5 pure live DX12 RTX 4050 Waystation & 3-Class Fleet showcase "
                f"(cppStation={used_cpp_station}, cppDart={used_cpp_dart}, cppKestrel={used_cpp_kestrel}, cppBulwark={used_cpp_bulwark}) -> {out_fleet}"
            )
            captured_paths.append(out_fleet)
        finally:
            for a in fleet_spawned:
                _destroy_actor(a)

        # -------------------------------------------------------------------
        # Frame 2: Close-Orbital Dorvi-293 II Bruneton Horizon + Multi-Galaxy & Biome Survey HUD
        # -------------------------------------------------------------------
        biome_spawned = []
        try:
            sphere = meshes["sphere"]
            m_planet = mats.get("M_SpacewarPlanet")
            m_atmo = mats.get("M_SpacewarAtmosphere")
            m_nebula = mats.get("M_SpacewarNebula")

            # Isolated orbital staging zone inside the 28000 cm starfield sphere so the (0,0,0) ringed
            # hero planet & ring plane never clip into Dorvi-293 II's sunlit low-orbit horizon.
            stage_base = unreal.Vector(-9500.0, -9500.0, -9500.0)
            d2_loc = unreal.Vector(stage_base.x + 1150.0, stage_base.y + 820.0, stage_base.z - 1420.0)
            d2_sun_loc = unreal.Vector(stage_base.x + 5800.0, stage_base.y - 2600.0, stage_base.z + 1800.0)

            d2_light = _spawn_actor(unreal.PointLight, d2_sun_loc, transient=True)
            if d2_light is not None:
                dlc = d2_light.point_light_component
                dlc.set_mobility(unreal.ComponentMobility.MOVABLE)
                dlc.set_editor_property("use_inverse_squared_falloff", False)
                dlc.set_editor_property("light_falloff_exponent", 1.15)
                dlc.set_intensity(16.0)
                dlc.set_attenuation_radius(30000.0)
                dlc.set_light_color(unreal.LinearColor(1.0, 0.92, 0.78, 1.0))
                biome_spawned.append(d2_light)

            # Subtle deep-space volumetric nebula backdrop behind Dorvi-293 II's dark-space sky
            if m_nebula is not None:
                d2_neb_mid = _create_mid(world, m_nebula)
                if d2_neb_mid:
                    d2_neb_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(0.08, 0.36, 0.56, 1.0))
                    d2_neb_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(0.46, 0.16, 0.28, 1.0))
                    d2_neb_mid.set_vector_parameter_value("FilamentColor", unreal.LinearColor(0.95, 0.62, 0.26, 1.0))
                    d2_neb_mid.set_vector_parameter_value("LightDir", unreal.LinearColor(0.75, -0.45, 0.48, 1.0))
                    d2_neb_mid.set_scalar_parameter_value("DensityScale", 1.25)
                    d2_neb_mid.set_scalar_parameter_value("AbsorptionCoeff", 1.55)
                    d2_neb_mid.set_scalar_parameter_value("AnisotropyG", 0.55)
                    d2_neb_mid.set_scalar_parameter_value("SeedOffset", 11.4)
                    d2_neb_mid.set_scalar_parameter_value("MaxSteps", 20.0)
                    d2_neb_mid.set_scalar_parameter_value("Intensity", 1.45)
                biome_spawned.append(
                    _spawn_transient_mesh(
                        sphere,
                        d2_neb_mid or m_nebula,
                        unreal.Vector(stage_base.x + 6200.0, stage_base.y + 4200.0, stage_base.z + 2400.0),
                        unreal.Rotator(10.0, 20.0, -15.0),
                        unreal.Vector(42.0, 32.0, 26.0),
                        "S5_Dorvi293II_BgNebula",
                    )
                )

            d2_mid = _create_mid(world, m_planet)
            if d2_mid:
                d2_mid.set_vector_parameter_value("PrimaryColor", unreal.LinearColor(0.06, 0.24, 0.30, 1.0))
                d2_mid.set_vector_parameter_value("SecondaryColor", unreal.LinearColor(0.78, 0.52, 0.18, 1.0))
                d2_mid.set_scalar_parameter_value("SeedOffset", 22.8)
                d2_mid.set_scalar_parameter_value("CraterStrength", 0.22)
                d2_mid.set_scalar_parameter_value("OceanLevel", 0.45)
                d2_mid.set_scalar_parameter_value("VolcanicEmission", 0.48)
            biome_spawned.append(
                _spawn_transient_mesh(
                    sphere,
                    d2_mid or m_planet,
                    d2_loc,
                    unreal.Rotator(14.0, -8.0, 32.0),
                    unreal.Vector(32.0, 32.0, 32.0),
                    "S5_Dorvi293II_AnomalousPlanet",
                )
            )

            # Grazing solar vector illuminating an emerald-teal Bruneton twilight limb
            sd_v = unreal.Vector(d2_sun_loc.x - d2_loc.x, d2_sun_loc.y - d2_loc.y, d2_sun_loc.z - d2_loc.z)
            sd_l = max(math.sqrt(sd_v.x ** 2 + sd_v.y ** 2 + sd_v.z ** 2), 1e-4)
            d2_atmo_mid = _create_mid(world, m_atmo)
            if d2_atmo_mid:
                d2_atmo_mid.set_vector_parameter_value(
                    "SunDir", unreal.LinearColor(sd_v.x / sd_l, sd_v.y / sd_l, sd_v.z / sd_l, 1.0)
                )
                d2_atmo_mid.set_vector_parameter_value("RayleighColor", unreal.LinearColor(0.18, 0.84, 0.76, 1.0))
                d2_atmo_mid.set_scalar_parameter_value("OpticalDepth", 2.25)
                d2_atmo_mid.set_scalar_parameter_value("MieFactor", 0.72)
                d2_atmo_mid.set_scalar_parameter_value("NormalizedAltitude", 0.12)
                d2_atmo_mid.set_scalar_parameter_value("Intensity", 2.55)
            biome_spawned.append(
                _spawn_transient_mesh(
                    sphere,
                    d2_atmo_mid or m_atmo,
                    d2_loc,
                    unreal.Rotator(0.0, 0.0, 0.0),
                    unreal.Vector(33.7, 33.7, 33.7),
                    "S5_Dorvi293II_BrunetonAtmo",
                )
            )

            cam_bio = unreal.Vector(stage_base.x - 1650.0, stage_base.y - 1200.0, stage_base.z + 760.0)
            cam_bio_rot = _look_at_rotator(
                cam_bio,
                unreal.Vector(stage_base.x + 880.0, stage_base.y + 420.0, stage_base.z - 220.0),
            )
            out_bio = capture_scene_to_png(
                world,
                cam_bio,
                cam_bio_rot,
                os.path.join(output_dir, "phase8_multigalaxy_and_biomes.png"),
                width=width,
                height=height,
                fov_deg=54.0,
            )
            composite_phase8_multigalaxy_and_biomes(out_bio)
            _log(
                f"Composited Sprint 5 Industrial Celestial Cartography Multi-Galaxy (5 morphologies) & "
                f"Low-Orbit Planetary Biome Survey HUD onto live DX12 RTX 4050 Dorvi-293 II horizon render -> {out_bio}"
            )
            captured_paths.append(out_bio)
        finally:
            for a in biome_spawned:
                _destroy_actor(a)
    finally:
        for actor in spawned:
            _destroy_actor(actor)

    return captured_paths


# ---------------------------------------------------------------------------
# CLI Entry Point
# ---------------------------------------------------------------------------

def _parse_args(argv):
    parser = argparse.ArgumentParser(description="Generate SPACEWAR UE 5.9 materials, LUT, MetaSound, Enhanced Input, L_Dorvi293 map, benchmark & captures.")
    parser.add_argument("--skip-materials", action="store_true", help="Do not generate/rebuild materials.")
    parser.add_argument("--skip-lut", action="store_true", help="Do not regenerate T_SpacewarAtmoTransmittanceLUT.")
    parser.add_argument("--skip-metasound", action="store_true", help="Do not regenerate MS_Kestrel7_HullHum.")
    parser.add_argument("--skip-input", action="store_true", help="Do not regenerate /Game/Spacewar/Input Enhanced Input assets.")
    parser.add_argument("--skip-map", action="store_true", help="Do not regenerate /Game/Spacewar/Maps/L_Dorvi293.")
    parser.add_argument("--capture-dir", default=os.environ.get("SPACEWAR_CAPTURE_DIR", ""), help="Output dir for RTX 4050 PNG captures.")
    parser.add_argument(
        "--capture-mode",
        choices=("sprint5", "sprint4", "sprint3", "sprint2", "sprint1", "all"),
        default=os.environ.get("SPACEWAR_CAPTURE_MODE", "sprint5"),
        help="Which RTX 4050 showcase capture suite to execute when --capture-dir is set (default: sprint5).",
    )
    parser.add_argument(
        "--benchmark-out",
        default=os.environ.get("SPACEWAR_BENCHMARK_OUT", ""),
        help="Optional output JSON path for RTX 4050 multi-preset GPU frame-time benchmark (e.g. rtx4050_profile.json).",
    )
    parser.add_argument(
        "--benchmark-frames",
        type=int,
        default=int(os.environ.get("SPACEWAR_BENCHMARK_FRAMES", "12")),
        help="Measured GPU frames per scalability preset (default: 12).",
    )
    parser.add_argument(
        "--capture-only",
        action="store_true",
        default=os.environ.get("SPACEWAR_CAPTURE_ONLY", "0") in ("1", "true", "True"),
        help="Skip authoring and only capture rendered frames / run benchmark.",
    )
    parser.add_argument("--res", default=os.environ.get("SPACEWAR_CAPTURE_RES", "1920x1080"), help="Capture resolution WxH.")
    # Ignore any Unreal Engine command-line flags forwarded into sys.argv.
    known, _unknown = parser.parse_known_args(argv)
    return known


def main(argv=None) -> int:
    args = _parse_args(sys.argv[1:] if argv is None else argv)

    if not args.capture_only:
        atmo_lut = None
        if not args.skip_lut:
            atmo_lut = generate_bruneton_transmittance_lut()
        if not args.skip_materials:
            generate_all_materials(transmittance_lut=atmo_lut)
        if not args.skip_metasound:
            generate_metasound_assets()
        if not args.skip_input:
            generate_enhanced_input_assets()
        if not args.skip_map:
            generate_dorvi293_map()
        save_spacewar_assets()

    try:
        w_str, h_str = args.res.lower().split("x", 1)
        width, height = int(w_str), int(h_str)
    except Exception:
        width, height = 1920, 1080

    if (args.capture_dir or args.benchmark_out) and args.capture_only and EAL.does_asset_exist(DORVI293_MAP_PATH):
        level_sub = _get_level_editor_subsystem()
        if level_sub is not None:
            level_sub.load_level(DORVI293_MAP_PATH)
        else:
            unreal.EditorLevelLibrary.load_level(DORVI293_MAP_PATH)

    if args.benchmark_out:
        bench_path = run_rtx4050_scalability_benchmark(
            args.benchmark_out,
            width=width,
            height=height,
            frames_per_preset=args.benchmark_frames,
        )
        _log(f"BENCHMARK_READY: {bench_path}")

    if args.capture_dir:
        paths = []
        if args.capture_mode in ("sprint1", "all"):
            paths.extend(capture_dorvi293_screenshots(args.capture_dir, width=width, height=height))
        if args.capture_mode in ("sprint2", "all"):
            paths.extend(capture_sprint2_screenshots(args.capture_dir, width=width, height=height))
        if args.capture_mode in ("sprint3", "all"):
            paths.extend(capture_sprint3_screenshots(args.capture_dir, width=width, height=height))
        if args.capture_mode in ("sprint4", "all"):
            paths.extend(capture_sprint4_screenshots(args.capture_dir, width=width, height=height))
        if args.capture_mode in ("sprint5", "all"):
            paths.extend(capture_sprint5_screenshots(args.capture_dir, width=width, height=height))
        for p in paths:
            _log(f"SCREENSHOT_READY: {p}")

    _log("SPACEWAR UE 5.9 asset generation script finished cleanly.")
    return 0


if __name__ == "__main__":
    main()
