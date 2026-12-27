# Inventário do Visteon Studio

Levantamento local anterior à montagem UI14. A leitura sequencial abrangeu 131.919 arquivos regulares, com cálculo de SHA-256 por conteúdo físico, mais 7.406 links simbólicos registrados sem seguir o destino. Total de 139.325 entradas, excluídos os metadados .git. As somas incluem cópias e links. O levantamento mede cobertura de leitura, sem implicar revisão manual de cada linha ou execução dos binários.

O quadro inclui dependências, arquivos extraídos, caches, testes e versões antigas. Para preservar material privado, os arquivos ignorados pelo Git aparecem agrupados. A lista abaixo identifica os caminhos versionados no levantamento. Para conferir a revisão atual, use `git ls-files` e `git log -- caminho`.

| Área | Entradas | Bytes | Versionadas |
|---|---:|---:|---:|
| (raiz) | 8 | 19742 | 7 |
| .build | 5082 | 651949925 | 0 |
| Sources/StudioCore | 16 | 88389 | 16 |
| Sources/VisteonStudio | 16 | 216564 | 16 |
| Sources/vstudio | 1 | 15478 | 1 |
| Tests/StudioCoreTests | 4 | 22355 | 4 |
| Tests/VisteonStudioTests | 7 | 48147 | 7 |
| dist | 30 | 80097567 | 1 |
| docs | 1597 | 793486662 | 18 |
| emulator/b8-lab | 46 | 45931156 | 0 |
| emulator/coding | 1 | 78 | 0 |
| emulator/firmware | 1 | 223362048 | 0 |
| emulator/media | 1 | 67108864 | 0 |
| emulator/mib-reference | 4331 | 294100348 | 0 |
| emulator/native-executive-lab | 3 | 672293 | 0 |
| emulator/performance-native | 3 | 3887620 | 0 |
| emulator/performance-pt | 15 | 8856704 | 0 |
| emulator/rcd330-fw | 103000 | 9094987061 | 94 |
| emulator/redesign-assets-v1 | 343 | 432292 | 0 |
| emulator/redesign-assets-v2 | 343 | 420448 | 0 |
| emulator/redesign-encoded-v1 | 3 | 775138 | 0 |
| emulator/redesign-encoded-v2 | 3 | 769069 | 0 |
| emulator/redesign-guest | 3 | 232348 | 0 |
| emulator/redux-lab | 2818 | 468943195 | 0 |
| emulator/variants | 25 | 5846763520 | 0 |
| third_party/rcd330-noname-mods | 19683 | 390085498 | 0 |
| third_party/rcd330-noname-redux | 1851 | 232688780 | 0 |
| tools | 9 | 37526 | 9 |
| tools/__pycache__ | 4 | 25894 | 0 |
| tools/b8 | 67 | 5630700 | 66 |
| tools/guest_vehicle | 11 | 95604 | 11 |

## Onde trabalhar

- Sources contém a interface macOS, o núcleo de análise e a ferramenta de linha de comando.
- Tests contém os testes unitários, de abertura e de rotas em QEMU.
- tools/b8 reúne o desenho em C, a geração de recursos em Swift, a montagem ARM e o código da versão WebKit em colab.
- emulator reúne a base de laboratório, variantes e ferramentas de emulação. O material extraído permanece local.
- dist contém a prévia HTML rastreada e compilações locais para Mac. A pasta recovery guarda aplicativos de Mac.
- third_party guarda referências e dependências externas. .build contém resultados intermediários do Swift.
- docs concentra as análises históricas. Para saber a versão do Jetta, consulte [a ficha da central](HISTORICO-MIB2.md).

## Arquivos versionados na leitura

### (raiz) 

- `.gitignore`
- `Package.swift`
- `README.md`
- `make-app.sh`
- `make-b8-fiel.sh`
- `make-b8.sh`
- `make-mib2.sh`

### Sources/StudioCore 

- `Sources/StudioCore/Compatibility.swift`
- `Sources/StudioCore/ExecutiveLayout.swift`
- `Sources/StudioCore/Extractor.swift`
- `Sources/StudioCore/Firmware.swift`
- `Sources/StudioCore/Fixture.swift`
- `Sources/StudioCore/GraphicsPackage.swift`
- `Sources/StudioCore/LiveMenuLayout.swift`
- `Sources/StudioCore/NativeExecutiveTheme.swift`
- `Sources/StudioCore/OVG.swift`
- `Sources/StudioCore/Project.swift`
- `Sources/StudioCore/Signals.swift`
- `Sources/StudioCore/TarArchive.swift`
- `Sources/StudioCore/TelemetryLayout.swift`
- `Sources/StudioCore/TextureCategory.swift`
- `Sources/StudioCore/VehicleLab.swift`
- `Sources/StudioCore/VersionStore.swift`

### Sources/VisteonStudio 

- `Sources/VisteonStudio/App.swift`
- `Sources/VisteonStudio/CarPlayLabView.swift`
- `Sources/VisteonStudio/CarPlayWindowPreview.swift`
- `Sources/VisteonStudio/CustomizationView.swift`
- `Sources/VisteonStudio/EditorView.swift`
- `Sources/VisteonStudio/EmulatorEngine.swift`
- `Sources/VisteonStudio/EmulatorView.swift`
- `Sources/VisteonStudio/ExecutiveEmulatorLauncher.swift`
- `Sources/VisteonStudio/ExecutiveLiveMenu.swift`
- `Sources/VisteonStudio/ExecutiveVehiclePanel.swift`
- `Sources/VisteonStudio/FirmwareViews.swift`
- `Sources/VisteonStudio/LightweightMIB.swift`
- `Sources/VisteonStudio/MIB2Theme.swift`
- `Sources/VisteonStudio/PanelView.swift`
- `Sources/VisteonStudio/SimulatorView.swift`
- `Sources/VisteonStudio/StudioModel.swift`

### Sources/vstudio 

- `Sources/vstudio/main.swift`

### Tests/StudioCoreTests 

- `Tests/StudioCoreTests/CoreTests.swift`
- `Tests/StudioCoreTests/ExecutiveLayoutTests.swift`
- `Tests/StudioCoreTests/LiveMenuLayoutTests.swift`
- `Tests/StudioCoreTests/NativeExecutiveThemeTests.swift`

### Tests/VisteonStudioTests 

- `Tests/VisteonStudioTests/EmulatorEngineTests.swift`
- `Tests/VisteonStudioTests/ExecutiveLiveMenuTests.swift`
- `Tests/VisteonStudioTests/GuestVehicleTests.swift`
- `Tests/VisteonStudioTests/MIB2StartupTests.swift`
- `Tests/VisteonStudioTests/NativeAcceptanceTests.swift`
- `Tests/VisteonStudioTests/PassatB8Tests.swift`
- `Tests/VisteonStudioTests/RadioFrameTests.swift`

### dist 

- `dist/MIB2-Jetta.html`

### docs 

- `docs/ANALISE-MODS-5516.md`
- `docs/AUDITORIA-EXTRACAO.md`
- `docs/CONEXOES.md`
- `docs/DESCOBERTAS.md`
- `docs/EMULACAO-DIAGNOSTICO.md`
- `docs/EMULACAO-EXECUTIVO-B8.md`
- `docs/EMULACAO-LAYOUT-VEICULO.md`
- `docs/EMULACAO-MENUS-E-MODS.md`
- `docs/HARDWARE.md`
- `docs/MATRIZ_COMPATIBILIDADE.md`
- `docs/MIB2-JETTA-BR7.md`
- `docs/MIB2-REFERENCIA-QNX.md`
- `docs/PASSAT-B8-QEMU.md`
- `docs/PERFORMANCE-NATIVA.md`
- `docs/PERSONALIZACAO.md`
- `docs/REDESIGN-NATIVO.md`
- `docs/REDUX-187C.md`
- `docs/UPDATE-5532-187C.md`

### emulator/rcd330-fw 

- `emulator/rcd330-fw/tools/arm_gl/gl_fb_shim.c`
- `emulator/rcd330-fw/tools/arm_hal_shim/hal_gpio_shim.c`
- `emulator/rcd330-fw/tools/arm_init/init.c`
- `emulator/rcd330-fw/tools/build_cfw_rootfs.py`
- `emulator/rcd330-fw/tools/build_dumper.py`
- `emulator/rcd330-fw/tools/build_gui.sh`
- `emulator/rcd330-fw/tools/build_hmi.sh`
- `emulator/rcd330-fw/tools/build_qemu.sh`
- `emulator/rcd330-fw/tools/build_rootfs.sh`
- `emulator/rcd330-fw/tools/build_shims.sh`
- `emulator/rcd330-fw/tools/export_public.sh`
- `emulator/rcd330-fw/tools/ghidra/VipExport.java`
- `emulator/rcd330-fw/tools/ghidra/VipSetup.java`
- `emulator/rcd330-fw/tools/ghidra/vip_headless.sh`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/alsa.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/cards/aliases.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/center_lfe.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/default.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/dmix.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/dpl.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/dsnoop.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/front.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/hdmi.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/iec958.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/modem.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/rear.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/side.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/surround40.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/surround41.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/surround50.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/surround51.conf`
- `emulator/rcd330-fw/tools/guest_alsa/usr/share/alsa/pcm/surround71.conf`
- `emulator/rcd330-fw/tools/guest_media.sh`
- `emulator/rcd330-fw/tools/hmi_qemu.py`
- `emulator/rcd330-fw/tools/prebuilt/README.md`
- `emulator/rcd330-fw/tools/pss_fat32.py`
- `emulator/rcd330-fw/tools/rcd330_coding.py`
- `emulator/rcd330-fw/tools/rcd330_gui/CMakeLists.txt`
- `emulator/rcd330-fw/tools/rcd330_gui/src/bezel_button.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/bezel_button.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/coding_bridge.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/coding_bridge.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/coding_tab.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/coding_tab.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/log_tab.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/log_tab.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/main.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/main_window.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/main_window.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/mqb_car_tab.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/mqb_car_tab.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/rfb_protocol.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/rfb_protocol.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/rfb_widget.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/rfb_widget.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/rotary_knob_widget.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/rotary_knob_widget.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/vehicle_tab.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/vehicle_tab.h`
- `emulator/rcd330-fw/tools/rcd330_gui/src/vip_client.cpp`
- `emulator/rcd330-fw/tools/rcd330_gui/src/vip_client.h`
- `emulator/rcd330-fw/tools/rcd330_gui/tests/test_rcd330_gui.cpp`
- `emulator/rcd330-fw/tools/run_rcd330.sh`
- `emulator/rcd330-fw/tools/tests/fixtures/hmi_reset_monitor.c`
- `emulator/rcd330-fw/tools/tests/fixtures/hmi_vmf_replay.c`
- `emulator/rcd330-fw/tools/tests/media_fixture.py`
- `emulator/rcd330-fw/tools/tests/test_bugfixes_and_coding.py`
- `emulator/rcd330-fw/tools/tests/test_emu_plan1_vip_pss_and_shims.py`
- `emulator/rcd330-fw/tools/tests/test_emu_plan2_gl_fb_shim.py`
- `emulator/rcd330-fw/tools/tests/test_emu_plan3_peripherals.py`
- `emulator/rcd330-fw/tools/tests/test_emu_plan4_variants_and_persistence.py`
- `emulator/rcd330-fw/tools/tests/test_emu_plan5_velocity.py`
- `emulator/rcd330-fw/tools/tests/test_gl_fb_shim.c`
- `emulator/rcd330-fw/tools/tests/test_hmi_boot.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_build.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_interactive.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_media.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_parity.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_phone.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_setup_calendar.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_setup_languages.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_setup_resets.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_sound.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_system_setup.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_tables.py`
- `emulator/rcd330-fw/tools/tests/test_hmi_tuner.py`
- `emulator/rcd330-fw/tools/tests/test_mqb_bap_engine.c`
- `emulator/rcd330-fw/tools/tests/test_mqb_car_bap.py`
- `emulator/rcd330-fw/tools/tests/test_plan1_tar_runner.py`
- `emulator/rcd330-fw/tools/tests/test_plan2_hardware_gpio_input.py`
- `emulator/rcd330-fw/tools/tests/test_plan3_rcs_boot_and_tuner.py`
- `emulator/rcd330-fw/tools/tests/test_plan4_display_performance.py`
- `emulator/rcd330-fw/tools/tests/test_rh850_vip_boot.py`
- `emulator/rcd330-fw/tools/tests/test_vip_tuner.py`

### tools 

- `tools/build_guest_vehicle_variant.py`
- `tools/build_native_executive_variant.py`
- `tools/design_native_resources.py`
- `tools/emu_ctl.py`
- `tools/emu_daemon.py`
- `tools/extract_mib_reference.py`
- `tools/mcf_reference_inventory.py`
- `tools/qnx6_inventory.py`
- `tools/test_emu_daemon.py`

### tools/b8 

- `tools/b8/Art11/glyphs.json`
- `tools/b8/Art11/glyphs.png`
- `tools/b8/Art11/jetta.webp`
- `tools/b8/Art11/modes.webp`
- `tools/b8/Assets.swift`
- `tools/b8/Dashboard.h`
- `tools/b8/JLanguages.h`
- `tools/b8/Jetta.h`
- `tools/b8/Native.h`
- `tools/b8/NativeMasks.swift`
- `tools/b8/PartAtlas.h`
- `tools/b8/Personalization.h`
- `tools/b8/StudioHD.h`
- `tools/b8/VisualOptions.h`
- `tools/b8/build.sh`
- `tools/b8/check.sh`
- `tools/b8/colab/EA888.webp`
- `tools/b8/colab/Jetta65.jpg`
- `tools/b8/colab/JettaInspection.png`
- `tools/b8/colab/JettaViews.png`
- `tools/b8/colab/Matrix.c`
- `tools/b8/colab/Studio10/build-template.py`
- `tools/b8/colab/Studio10/entertainment.js`
- `tools/b8/colab/Studio10/extra.css`
- `tools/b8/colab/Studio10/generate8.py`
- `tools/b8/colab/Studio10/layers.js`
- `tools/b8/colab/Studio10/locale.tsv`
- `tools/b8/colab/Studio10/map10.js`
- `tools/b8/colab/Studio10/polish.py`
- `tools/b8/colab/Studio10/studio-strings.tsv`
- `tools/b8/colab/Studio10/studio.js`
- `tools/b8/colab/Studio10/verifyFinal.js`
- `tools/b8/colab/Studio10/verifyFinal.swift.in`
- `tools/b8/colab/Studio10/web.html`
- `tools/b8/colab/Studio10/web10.html`
- `tools/b8/colab/Viewer.html`
- `tools/b8/colab/armcheck.py`
- `tools/b8/colab/build11.py`
- `tools/b8/colab/build12.py`
- `tools/b8/colab/checkScreens.py`
- `tools/b8/colab/diag.py`
- `tools/b8/colab/fullcheck.py`
- `tools/b8/colab/notebook.py`
- `tools/b8/colab/prepare.py`
- `tools/b8/colab/prepare10.py`
- `tools/b8/colab/prepare9.py`
- `tools/b8/colab/publish-local.py`
- `tools/b8/colab/publish10.py`
- `tools/b8/colab/vehicle.css`
- `tools/b8/colab/vehicle.js`
- `tools/b8/colab/verify-web.js`
- `tools/b8/colab/verify-webkit.swift`
- `tools/b8/colab/verify.py`
- `tools/b8/colab/verify10.js`
- `tools/b8/colab/verify10.swift`
- `tools/b8/colab/verify12.swift`
- `tools/b8/colab/verifyFinal.js`
- `tools/b8/colab/verifyFinal.swift`
- `tools/b8/colab/verifyGallery.swift`
- `tools/b8/colab/wasiprep.py`
- `tools/b8/colab/web10.html`
- `tools/b8/colab/webbuild.py`
- `tools/b8/colab/webbuild10.py`
- `tools/b8/colab/webprobe.py`
- `tools/b8/compileParts.cjs`
- `tools/b8/preview.c`

### tools/guest_vehicle 

- `tools/guest_vehicle/build_performance.sh`
- `tools/guest_vehicle/check_preview.sh`
- `tools/guest_vehicle/design_style.py`
- `tools/guest_vehicle/font.swift`
- `tools/guest_vehicle/font_pro.swift`
- `tools/guest_vehicle/preview.c`
- `tools/guest_vehicle/save_capture.sh`
- `tools/guest_vehicle/style_data.h`
- `tools/guest_vehicle/style_render.h`
- `tools/guest_vehicle/vehicle.c`
- `tools/guest_vehicle/vehicle_pro.h`

