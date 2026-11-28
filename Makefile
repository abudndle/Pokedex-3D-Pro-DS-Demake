# Native BlocksDS port build (C14 baseline, migration in progress)
export BLOCKSDS ?= /opt/blocksds/core
export BLOCKSDSEXT ?= /opt/blocksds/external
export WONDERFUL_TOOLCHAIN ?= /opt/wonderful
NAME := Pokedex3D_DS_BlocksDS
ARM_NONE_EABI_PATH ?= $(WONDERFUL_TOOLCHAIN)/toolchain/gcc-arm-none-eabi/bin/
CC := $(ARM_NONE_EABI_PATH)arm-none-eabi-gcc
NITROFSDIR ?= nitrofs
SOURCE_REQUIRED := main.c photo_album.c photo_viewer.c save_store.c ui_assets.c feature_menu.c move_dex.c challenge.c
MISSING := $(foreach f,$(SOURCE_REQUIRED),$(if $(wildcard source/$(f)),,source/$(f)))
.PHONY: all verify-source verify-assets clean
all: verify-source verify-assets
	@$(MAKE) -f Makefile.native rom
verify-source:
	@if [ -n "$(strip $(MISSING))" ]; then echo "ERROR: Native port source migration incomplete. Missing: $(MISSING)" >&2; exit 1; fi
verify-assets:
	@test -d "$(NITROFSDIR)" || { echo "ERROR: Private original-asset NitroFS directory missing: $(NITROFSDIR)" >&2; exit 1; }
	@python3 tools/check_private_release_assets.py --root "$(NITROFSDIR)" --release
clean:
	@rm -rf build Pokedex3D_DS_BlocksDS.nds

# Asset-free native compilation smoke test; never treated as a release ROM.
.PHONY: dev-rom
dev-rom:
	@$(MAKE) -f Makefile.native NITROFSDIR= rom

# Run portable host-side regression tests without Docker, assets, or Actions.
# DS-Homebrew builds similarly keep development tooling reproducible locally.
.PHONY: check-host
check-host:
	@sh tests/run_c355_photo_viewer.sh
	@sh tests/run_c356_photo_resume.sh
	@sh tests/run_c356_photo_identity.sh
	@sh tests/run_c357_slideshow.sh
	@sh tests/run_c358_evolution_navigation.sh
	@sh tests/run_c359_model_zoom.sh
	@sh tests/run_c360_move_navigation.sh
	@sh tests/run_c398_footer_layout.sh
	@sh tests/run_c400_album_touch.sh
	@sh tests/run_c401_entry_navigation.sh
	@sh tests/run_c402_saved_entry_browser.sh
	@sh tests/run_c403_description.sh
	@sh tests/run_c403_description_resume.sh
	@python3 -m unittest discover -s tests -p 'test_c403_description_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c402_saved_browser_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c401_entry_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c360_move_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c359_zoom_frame_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c358_evolution_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c357_slideshow_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c356_photo_resume_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c355_album_view_gate.py' -v
	@sh tests/run_c334_learnsets.sh
	@sh tests/run_c334_learnset_resume.sh
	@python3 -m unittest discover -s tests -p 'test_c334_fat_learnset_gate.py' -v
	@set -eu; for test in \
		run_c230_playback_controls.sh run_source_smoke.sh run_c174_native_p3ix_reader.sh run_c175_native_primitive_bridge.sh run_c176_native_primitive_draw.sh run_c177_native_vertex_stream.sh run_c178_native_geometry_pair.sh run_c289_native_vertex_uv.sh run_model_uv.sh run_preview_stream_fixture.sh run_c138_probe_contract.sh run_c104_original_ui_pages.sh run_c107_native_texture_alpha.sh run_c108_material_binding.sh run_c109_original_material_refs.sh run_c110_shader_caps.sh run_c118_title_audio.sh \
		run_menu_layout_smoke.sh run_dsi_feature_gating.sh run_c337_dsi_camera_session.sh run_c338_dsi_camera_preview.sh \
		run_feature_menu_smoke.sh run_save_store_smoke.sh run_c119_resume_idle.sh run_c121_deep_resume.sh run_c122_navigation_resume.sh run_c123_resume_integrity.sh run_c260_save_process_resume.sh \
		run_challenge_smoke.sh run_c331_challenge_text.sh run_c332_quiz_checkpoint.sh run_c333_species_details.sh run_c333_detail_resume.sh run_c335_nitro_bridge.sh run_move_dex_smoke.sh \
		run_c100_move_effect_view.sh \
		run_photo_album_smoke.sh run_custom_images.sh \
		run_bmp_loader.sh run_image_background.sh \
		run_settings_images.sh run_menu_navigation.sh run_c123_home_hotspots.sh \
		run_game_save_bridge.sh run_c81_records_smoke.sh \
		run_c82_dex_search.sh run_c83_search_touch.sh; do \
		echo "Running $$test"; sh "tests/$$test"; \
	done
	@python3 -m unittest discover -s tests -p 'test_c219_active_dex_sync.py' -v
	@python3 -m unittest discover -s tests -p 'test_c180_private_c5_coverage.py' -v
	@python3 -m unittest discover -s tests -p 'test_c183_private_geometry_batch.py' -v
	@python3 -m unittest discover -s tests -p 'test_c179_private_geometry_draw_probe.py' -v
	@python3 -m unittest discover -s tests -p 'test_asset_manifest.py' -v
	@python3 -m unittest discover -s tests -p 'test_inspect_ds3m.py' -v
	@python3 tests/test_private_ui_packager.py
	@tmp=$$(mktemp); trap 'rm -f "$$tmp"' EXIT; \
		cc -std=c11 -Wall -Wextra -Werror -Isource \
		tests/test_save_recovery.c source/save_store.c -o "$$tmp"; "$$tmp"

	@python3 -m unittest discover -s tests -p 'test_c76_model_texture_catalog_host.py' -v
	@python3 -m unittest discover -s tests -p 'test_c78_texture_loader_host.py' -v
	@python3 -m unittest discover -s tests -p 'test_c79_private_texture_manifest_builder.py' -v
	@python3 -m unittest discover -s tests -p 'test_c85_private_release_assets.py' -v
	@python3 -m unittest discover -s tests -p 'test_c132_private_recovery_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c133_c56_decoder.py' -v
	@python3 -m unittest discover -s tests -p 'test_c134_c56_geometry_bridge.py' -v
	@python3 -m unittest discover -s tests -p 'test_c135_missing_previews.py' -v
	@python3 -m unittest discover -s tests -p 'test_c136_native_uv_stage.py' -v
	@python3 -m unittest discover -s tests -p 'test_c137_private_asset_integration.py' -v
	@python3 -m unittest discover -s tests -p 'test_c138_native_preview_probe.py' -v
	@python3 -m unittest discover -s tests -p 'test_c140_c5_shader_inventory.py' -v
	@python3 -m unittest discover -s tests -p 'test_c141_c5_mesh_provenance.py' -v
	@python3 -m unittest discover -s tests -p 'test_c142_c5_track_index.py' -v
	@python3 -m unittest discover -s tests -p 'test_c143_c5_channel_groups.py' -v
	@python3 -m unittest discover -s tests -p 'test_c144_c5_timed_vectors.py' -v
	@python3 -m unittest discover -s tests -p 'test_c145_c5_packed_quaternions.py' -v
	@python3 -m unittest discover -s tests -p 'test_c146_c5_owner_control_fields.py' -v
	@python3 -m unittest discover -s tests -p 'test_c147_c5_named_nodes.py' -v
	@python3 -m unittest discover -s tests -p 'test_c148_c5_skeleton_hierarchy.py' -v
	@python3 -m unittest discover -s tests -p 'test_c149_original_skeleton_loader.py' -v
	@python3 -m unittest discover -s tests -p 'test_c150_skeleton_node_binding.py' -v
	@python3 -m unittest discover -s tests -p 'test_c222_private_track_binding_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c151_source_track_bindings.py' -v
	@python3 -m unittest discover -s tests -p 'test_c151_private_packer.py' -v
	@python3 -m unittest discover -s tests -p 'test_c223_private_animation_report.py' -v
	@python3 -m unittest discover -s tests -p 'test_c227_private_topology_batch.py' -v
	@python3 -m unittest discover -s tests -p 'test_c229_aligned_topology_batch.py' -v
	@python3 -m unittest discover -s tests -p 'test_c228_reference_topology_crosscheck.py' -v
	@python3 -m unittest discover -s tests -p 'test_c233_seam_geometry_crosscheck.py' -v
	@python3 -m unittest discover -s tests -p 'test_c234_partition_geometry_crosscheck.py' -v
	@python3 -m unittest discover -s tests -p 'test_c244_c5_obj_index_provenance.py' -v
	@python3 -m unittest discover -s tests -p 'test_c245_private_ordered_geometry_pair.py' -v
	@python3 -m unittest discover -s tests -p 'test_c247_private_global_xyz_candidate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c271_private_contiguous_xyz.py' -v
	@python3 -m unittest discover -s tests -p 'test_c248_geometry_only_nitrofs_gate.py' -v
	@python3 -m unittest discover -s tests -p 'test_c249_private_geometry_nitrofs.py' -v
	@python3 -m unittest discover -s tests -p 'test_c250_species_geometry_runtime.py' -v
	@python3 -m unittest discover -s tests -p 'test_c150_private_asset_integrity.py' -v
	@python3 -m unittest discover -s tests -p 'test_c154_native_chunk_probe.py' -v
	@python3 -m unittest discover -s tests -p 'test_c86_preview_bundle_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c87_original_material_declaration_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c88_original_material_references.py' -v
	@python3 -m unittest discover -s tests -p 'test_c89_mesh_descriptor_join_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c90_original_draw_material_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c91_color_name_vram_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c92_diagnostic_textured_preview_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c93_private_browser_bundle_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c94_original_obj_uv_alignment.py' -v
	@python3 -m unittest discover -s tests -p 'test_c96_native_chunk_stream.py' -v
	@python3 -m unittest discover -s tests -p 'test_c98_private_geometry_qa_nitrofs.py' -v
	@python3 -m unittest discover -s tests -p 'test_c99_linux_visual_evidence_audit.py' -v
	@python3 -m unittest discover -s tests -p 'test_c97_batched_chunk_io.py' -v
	@python3 -m unittest discover -s tests -p 'test_c102_original_audio_source_recovery.py' -v
	@python3 -m unittest discover -s tests -p 'test_c103_original_cwav_dsp_to_pcm.py' -v
	@python3 -m unittest discover -s tests -p 'test_c110_original_shader_capabilities.py' -v
	@python3 -m unittest discover -s tests -p 'test_c111_original_sampler_evidence.py' -v
	@python3 -m unittest discover -s tests -p 'test_c113_private_material_words.py' -v
	@python3 -m unittest discover -s tests -p 'test_c114_crossfile_source_consistency.py' -v
	@python3 -m unittest discover -s tests -p 'test_c114_original_sampler_differential.py' -v
	@python3 -m unittest discover -s tests -p 'test_c80_feature_parity.py' -v
	@python3 -m unittest discover -s tests -p 'test_c268_fat_album_gate.py' -v

# Validate ROM/RAM/VRAM/NitroFS size against DS/DSi hardware limits.
.PHONY: check-size
check-size: rom
	@python3 tools/check_size.py build/Pokedex3D_DS_BlocksDS.elf $(NITROFSDIR)

# C137 locally integrate an owner-supplied private NitroFS archive.
# Asset-free CI is NOT this target. Does not imply release readiness.
# Never upload/commit the resulting private ROM, image, or NitroFS files.
PRIVATE_NITROFS_ZIP ?=
PRIVATE_NITROFS_STAGE ?= private/c137_nitrofs_stage
.PHONY: private-qa-rom
private-qa-rom:
	@test -n "$(PRIVATE_NITROFS_ZIP)" || { echo "ERROR: set PRIVATE_NITROFS_ZIP to an authorized local package" >&2; exit 1; }
	@mkdir -p private/reports
	@python3 tools/c137_private_nitrofs_preflight.py --input "$(PRIVATE_NITROFS_ZIP)" --crc-all --require-preview-ready --output private/reports/C137_LOCAL_PREFLIGHT.json
	@python3 tools/c137_stage_private_nitrofs.py --input "$(PRIVATE_NITROFS_ZIP)" --dest "$(PRIVATE_NITROFS_STAGE)" --report private/reports/C137_LOCAL_STAGING.json
	@$(MAKE) -B -f Makefile.native NITROFSDIR="$(PRIVATE_NITROFS_STAGE)" rom
	@echo "Private original-asset development ROM built. Release fidelity NOT verified; run emulator/hardware QA separately."

# C138: exercise the ACTUAL compiled native C preview loader against a local
# private NitroFS directory; never upload original art, models, or screenshots.
P3D_HOST_CC ?= cc
PRIVATE_PREVIEW_EXPECTED_UV ?= 0
.PHONY: private-host-probe
private-host-probe:
	@test -d "$(PRIVATE_NITROFS_STAGE)/preview" || { echo "ERROR: stage the private NitroFS package first" >&2; exit 1; }
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT HUP INT TERM; \
	  $(P3D_HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST \
	    -Itools/host_stub -Isource source/preview_stream.c \
	    source/preview_chunk_stream.c source/model_uv.c \
	    tests/c138_native_preview_probe.c -o "$$tmp/native-preview-probe"; \
	  ln -s "$$(realpath "$(PRIVATE_NITROFS_STAGE)")" "$$tmp/nitrofs"; \
	  (cd "$$tmp" && ./native-preview-probe "$(PRIVATE_PREVIEW_EXPECTED_UV)")

# C149: test the real compiled native P3SK reader against private source rigs.
.PHONY: private-host-skeleton-probe
private-host-skeleton-probe:
	@test -d "$(PRIVATE_NITROFS_STAGE)/skeleton" || { echo "ERROR: stage private P3SK sidecars under $(PRIVATE_NITROFS_STAGE)/skeleton" >&2; exit 1; }
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT HUP INT TERM; \
	  $(P3D_HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Isource \
	    source/original_skeleton.c tests/c149_skeleton_probe.c -o "$$tmp/c149-skeleton-probe"; \
	  "$$tmp/c149-skeleton-probe" --all "$(PRIVATE_NITROFS_STAGE)/skeleton" 35840 4199

# C154: the ACTUAL native P3CS C loader over local private original C98 files.
.PHONY: private-host-c98-probe
private-host-c98-probe:
	@test -d "$(PRIVATE_NITROFS_STAGE)/preview" || { echo "ERROR: stage private C98 high-detail previews under $(PRIVATE_NITROFS_STAGE)/preview" >&2; exit 1; }
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT HUP INT TERM; \
	  $(P3D_HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Isource \
	    source/preview_chunk_stream.c tests/c154_chunk_probe.c -o "$$tmp/c154-probe"; \
	  "$$tmp/c154-probe" --all "$(PRIVATE_NITROFS_STAGE)/preview" 500 1499 893666

# C179: validate a private verified source-geometry pair through the ACTUAL
# compiled native pair loader and GL adapter. No original data in public CI.
PRIVATE_P3VX ?=
PRIVATE_P3IX ?=
PRIVATE_MODEL ?=
PRIVATE_TRIANGLES ?=
.PHONY: private-geometry-draw-probe
private-geometry-draw-probe:
	@test -n "$(PRIVATE_P3VX)" -a -n "$(PRIVATE_P3IX)" -a -n "$(PRIVATE_MODEL)" -a -n "$(PRIVATE_TRIANGLES)" || { echo "Set PRIVATE_P3VX, PRIVATE_P3IX, PRIVATE_MODEL, PRIVATE_TRIANGLES" >&2; exit 1; }
	@sh tests/run_c179_private_geometry_draw_probe.sh "$(PRIVATE_P3VX)" "$(PRIVATE_P3IX)" "$(PRIVATE_MODEL)" "$(PRIVATE_TRIANGLES)"