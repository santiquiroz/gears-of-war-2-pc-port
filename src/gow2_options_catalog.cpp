// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// PC Options menu data: every row in on-screen order, plus the UI strings.
#include "gow2_options_catalog.h"
#include "gow2_graphics_quality.h"

namespace rex::glue::options {
namespace {

std::string_view Pick(std::string_view en, std::string_view es, Lang lang) {
  if (lang == Lang::kEs && !es.empty()) return es;
  return en;
}

Choice C(std::string_view value, std::string_view en, std::string_view es = {}) {
  return Choice{.value = value, .label_en = en, .label_es = es};
}

Choice V(std::string_view value) {
  return Choice{.value = value, .label_en = value, .label_es = value};
}

void AddDisplay(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "window_mode",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kDesktop,
      .label_en = "Window mode",
      .label_es = "Modo de pantalla",
      .help_en =
          "How the game fills the screen. Borderless switches to other apps instantly; exclusive "
          "fullscreen can lower latency.",
      .help_es =
          "Cómo ocupa la pantalla el juego. Sin bordes cambia de app al instante; la pantalla "
          "completa exclusiva puede bajar la latencia.",
      .choices = {
          C("windowed", "Windowed", "Ventana"),
          C("borderless", "Borderless fullscreen", "Pantalla completa sin bordes"),
          C("exclusive", "Exclusive fullscreen", "Pantalla completa exclusiva"),
      }});
  out.push_back(Setting{
      .id = "monitor",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kDesktop,
      .dynamic_choices = true,
      .label_en = "Display",
      .label_es = "Monitor",
      .help_en = "The monitor the game shows on.",
      .help_es = "El monitor donde se ve el juego."});
  out.push_back(Setting{
      .id = "window_size",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kDesktop,
      .label_en = "Window size",
      .label_es = "Tamaño de la ventana",
      .help_en = "Size of the window in windowed mode.",
      .help_es = "Tamaño de la ventana en modo ventana.",
      .choices = {
          C("auto", "Game resolution", "Resolución del juego"),
          V("1280x720"),
          V("1600x900"),
          V("1920x1080"),
          V("2560x1440"),
          V("3840x2160"),
      },
      .visible_if_id = "window_mode",
      .visible_if_value = "windowed"});
  out.push_back(Setting{
      .id = "gow2_gpu",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .dynamic_choices = true,
      .label_en = "Graphics card",
      .label_es = "Tarjeta gráfica",
      .help_en =
          "The GPU the game renders on. Automatic picks the one Windows sets as high performance.",
      .help_es =
          "La GPU que dibuja el juego. Automática usa la que Windows marca como de alto rendimiento."});
  out.push_back(Setting{
      .id = "vsync",
      .tab = Tab::kDisplay,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "VSync",
      .label_es = "Sincronización vertical",
      .help_en = "Syncs frames to the display to stop tearing. Off lowers latency.",
      .help_es =
          "Sincroniza los cuadros con la pantalla para evitar cortes. Apagada baja la latencia."});
  out.push_back(Setting{
      .id = "gow2_unlock_fps",
      .tab = Tab::kDisplay,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Unlock frame rate",
      .label_es = "Desbloquear FPS",
      .help_en =
          "Lifts the game's 30 fps cap (community patch). Turn VSync off to go above your display's "
          "refresh rate. On phones it is on by default, with a 45 fps limit.",
      .help_es =
          "Quita el tope de 30 FPS del juego (parche de la comunidad). Apaga la sincronización "
          "vertical para pasar la frecuencia del monitor. En teléfonos viene activado, con límite de 45 FPS."});
  out.push_back(Setting{
      .id = "gow2_fps_cap",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Frame rate limit",
      .label_es = "Límite de FPS",
      .help_en = "Requires Unlock frame rate. Limits game frames; VSync and performance can lower FPS. The VRR option stays below the monitor refresh to keep G-Sync/FreeSync active. Phones default to 45, lowered to the nearest rate that divides the screen refresh (40 at 120 Hz, 45 at 90 Hz) so every frame lasts the same.",
      .help_es = "Requiere Desbloquear FPS. Limita los cuadros del juego; VSync y el rendimiento pueden bajar los FPS. La opción VRR queda por debajo de la frecuencia para mantener G-Sync/FreeSync activos. En teléfonos el valor por defecto es 45, bajado a la tasa más cercana que divide la frecuencia de la pantalla (40 a 120 Hz, 45 a 90 Hz) para que todos los frames duren lo mismo.",
      .choices = {
          C("0", "Off", "Sin límite"),
          C("-1", "Monitor refresh - 3 (VRR)", "Frecuencia del monitor - 3 (VRR)"),
          V("30"),
          V("45"),
          V("60"),
          V("75"),
          V("90"),
          V("120"),
          V("144"),
          V("165"),
          V("240"),
      }});
  out.push_back(Setting{
      .id = "gow2_fps_cap_adaptive",
      .tab = Tab::kDisplay,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Adaptive frame rate limit",
      .label_es = "Límite de fps adaptativo",
      .help_en =
          "When the game cannot hold the frame rate limit, step it down to the next even rate (for "
          "example 45 to 40 or 30) and try the higher one again later. On by default on Android.",
      .help_es =
          "Cuando el juego no logra sostener el límite de fps, lo baja al siguiente ritmo parejo "
          "(por ejemplo de 45 a 40 o 30) y vuelve a probar el más alto después. Activado por "
          "defecto en Android."});
  out.push_back(Setting{
      .id = "gow2_widescreen",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Aspect ratio",
      .label_es = "Formato de pantalla",
      .help_en = "Auto follows displays outside the 16:9 tolerance. Wider ratios widen the view; 16:10 and narrower ratios extend the view vertically. 16:9 (Original) uses the original 16:9 format. Videos and some menus remain 16:9.",
      .help_es = "Automático se ajusta a pantallas fuera del margen de 16:9. Los formatos anchos amplían la vista; 16:10 y los más estrechos la amplían hacia arriba y abajo. 16:9 (Original) usa el formato original 16:9. Los videos y algunos menús siguen en 16:9.",
      .choices = {
          C("auto", "Automatic", "Automático"),
          C("off", "16:9 (Original)", "16:9 (Original)"),
          C("16:10", "16:10", "16:10"),
          C("4:3", "4:3", "4:3"),
          C("21:9", "21:9", "21:9"),
          C("32:9", "32:9", "32:9"),
      }});
  out.push_back(Setting{
      .id = "gow2_fov",
      .tab = Tab::kDisplay,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Field of view",
      .label_es = "Campo de visión",
      .help_en =
          "Widens or narrows the gameplay camera. 100 % is the original; aiming keeps its zoom and cinematics keep their framing.",
      .help_es =
          "Amplía o reduce la cámara del juego. 100 % es la original; al apuntar se mantiene el zoom y las cinemáticas conservan su encuadre.",
      .min = 70,
      .max = 130,
      .step = 5,
      .decimals = 0,
      .unit = "%"});
  out.push_back(Setting{
      .id = "present_hdr",
      .tab = Tab::kDisplay,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .label_en = "HDR",
      .label_es = "HDR",
      .help_en =
          "HDR10 output. Needs an HDR display with HDR turned on in Windows; otherwise the game "
          "stays in SDR. Direct3D 12 only.",
      .help_es =
          "Salida HDR10. Necesita una pantalla HDR con HDR activado en Windows; si no, el juego "
          "sigue en SDR. Solo Direct3D 12."});
  out.push_back(Setting{
      .id = "present_hdr_paper_white_nits",
      .tab = Tab::kDisplay,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "HDR brightness",
      .label_es = "Brillo HDR",
      .help_en = "Brightness of white and of the menus, in nits. Raise it in a bright room.",
      .help_es = "Brillo del blanco y de los menús, en nits. Súbelo en una habitación iluminada.",
      .min = 80,
      .max = 500,
      .step = 10,
      .decimals = 0,
      .unit = " nits",
      .visible_if_id = "present_hdr",
      .visible_if_value = "true"});
  out.push_back(Setting{
      .id = "present_hdr_peak_nits",
      .tab = Tab::kDisplay,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "HDR peak brightness",
      .label_es = "Brillo máximo HDR",
      .help_en = "The brightest highlight, in nits. Use what your display reaches (often 600 to 1000).",
      .help_es = "El punto más brillante, en nits. Usa lo que alcanza tu pantalla (suele ser de 600 a "
                 "1000).",
      .min = 400,
      .max = 4000,
      .step = 100,
      .decimals = 0,
      .unit = " nits",
      .visible_if_id = "present_hdr",
      .visible_if_value = "true"});
  out.push_back(Setting{
      .id = "gow2_menu_scale",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Menu size",
      .label_es = "Tamaño del menú",
      .help_en = "Changes the size of PC Options text and controls.",
      .help_es = "Cambia el tamaño del texto y los controles de Opciones de PC.",
      .choices = {
          C("75", "75%", "75%"), C("100", "100%", "100%"), C("125", "125%", "125%"),
      }});
  out.push_back(Setting{
      .id = "gow2_show_fps",
      .tab = Tab::kDisplay,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Frame counter",
      .label_es = "Contador de FPS",
      .help_en =
          "Shows the game's frames per second and frame time in a corner, counted once per game frame "
          "(so it reads the game's speed, not the screen's refresh).",
      .help_es =
          "Muestra en una esquina los cuadros por segundo del juego y el tiempo por cuadro, contados una "
          "vez por cuadro del juego (mide la velocidad del juego, no el refresco de la pantalla)."});
  out.push_back(Setting{
      .id = "present_letterbox",
      .tab = Tab::kDisplay,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      // On PC the game's display size follows the window, so there are no bars to remove.
      .platforms = kAndroid,
      .label_en = "Keep 16:9 shape",
      .label_es = "Mantener formato 16:9",
      .help_en =
          "On: a wider screen shows black bars at the sides. Off: the picture fills the screen, cropped up "
          "to 10 % at the top and bottom (the TV safe area) and stretched sideways for the rest.",
      .help_es =
          "Encendido: una pantalla más ancha muestra barras negras a los lados. Apagado: la imagen llena la "
          "pantalla, recortada hasta un 10 % arriba y abajo (el área segura de la TV) y estirada a lo ancho "
          "en el resto."});
  out.push_back(Setting{
      .id = "present_android_frame_rate",
      .tab = Tab::kDisplay,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAndroid,
      .label_en = "Display refresh hint",
      .label_es = "Frecuencia de pantalla",
      .help_en = "Refresh rate the game asks Android for. 30 saves battery and heat.",
      .help_es = "Frecuencia que el juego le pide a Android. 30 ahorra batería y calor.",
      .choices = {
          C("0", "Phone default", "La del teléfono"),
          V("30"),
          V("60"),
          V("90"),
          V("120"),
      }});
}

void AddGraphicsUpscaling(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "gpu_backend",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .label_en = "Graphics API",
      .label_es = "API gráfica",
      .help_en = "Direct3D 12 is the tested path and the only one with FSR 2/3/4 and DLSS. Vulkan is "
                 "experimental: try it if your GPU driver crashes or stutters with Direct3D 12. On Vulkan only "
                 "the FSR 1 and CAS present effects work, and texture packs and mod textures do not load.",
      .help_es = "Direct3D 12 es el camino probado y el único con FSR 2/3/4 y DLSS. Vulkan es experimental: "
                 "pruébalo si el driver de tu GPU se cuelga o da tirones con Direct3D 12. En Vulkan solo "
                 "funcionan los efectos de presentación FSR 1 y CAS, y los packs de texturas y las texturas "
                 "de mods no cargan.",
      .choices = {
          C("any", "Automatic (Direct3D 12)", "Automático (Direct3D 12)"),
          C("d3d12", "Direct3D 12", "Direct3D 12"),
          C("vulkan", "Vulkan (experimental)", "Vulkan (experimental)"),
      }});
  out.push_back(Setting{
      .id = "gow2_native_renderer",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Renderer",
      .label_es = "Renderizador",
      .help_en = "Native draws the game's render targets and resolves directly on your GPU; emulated goes "
                 "through the console's EDRAM like Xenia. Automatic picks emulated on PC (native shows smearing "
                 "on some cards, issue #26) and native on Android. Native is faster: choose it if it looks right "
                 "on your GPU.",
      .help_es = "Nativo dibuja los render targets y resolves del juego directamente en tu GPU; emulado pasa "
                 "por la EDRAM de la consola como Xenia. Automático elige emulado en PC (el nativo deja manchas "
                 "en algunas tarjetas, issue #26) y nativo en Android. Nativo es más rápido: elígelo si en tu GPU "
                 "se ve bien.",
      .choices = {
          C("auto", "Automatic (best for this GPU)", "Automático (el mejor para esta GPU)"),
          C("on", "Native", "Nativo"),
          C("off", "Emulated (EDRAM)", "Emulado (EDRAM)"),
      }});
  out.push_back(Setting{
      .id = "gow2_native_frontend",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Draw source",
      .label_es = "Origen de los draws",
      .help_en = "Direct3D takes the indexed draws (about 90 % of them), their state and their shaders straight "
                 "from the game's Direct3D calls; the rest still go through the emulated GPU commands. Console "
                 "commands replays every draw from the emulated GPU command stream. Automatic picks console "
                 "commands on PC and on Mali phones, where they run faster, and Direct3D calls on other phones. On "
                 "PC, Direct3D calls can halve the frame rate: leave it on Automatic.",
      .help_es = "Direct3D toma los draws indexados (cerca del 90 %), su estado y sus shaders directamente de las "
                 "llamadas Direct3D del juego; el resto aún pasa por los comandos de la GPU emulada. Comandos de "
                 "consola reproduce todos los draws desde el flujo de comandos de la GPU emulada. Automático elige "
                 "comandos de consola en PC y en teléfonos con Mali, donde corren más rápido, y llamadas Direct3D "
                 "en los demás teléfonos. En PC, las llamadas Direct3D pueden dejar los FPS a la mitad: déjalo en "
                 "Automático.",
      .choices = {
          C("auto", "Automatic", "Automático"),
          C("on", "Direct3D calls (slower on PC)", "Llamadas Direct3D (más lento en PC)"),
          C("off", "Console commands", "Comandos de consola"),
      }});
  out.push_back(Setting{
      .id = "swap_post_effect",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Anti-aliasing",
      .label_es = "Antialiasing",
      .help_en = "Smooths jagged edges on the finished image. FXAA is cheap; Extreme smooths more and blurs a "
                 "little more.",
      .help_es = "Suaviza los bordes dentados de la imagen terminada. FXAA cuesta poco; Extremo suaviza más y "
                 "desenfoca un poco más.",
      .choices = {
          C("none", "Off", "Apagado"),
          C("fxaa", "FXAA"),
          C("fxaa_extreme", "FXAA Extreme", "FXAA extremo"),
      }});
  out.push_back(Setting{
      .id = "resolution_scale",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Internal resolution",
      .label_es = "Resolución interna",
      .help_en = "Resolution the game renders at. Higher is sharper and costs more GPU time. The default is automatic: 1440p on a dedicated GPU, 720p on an integrated one.",
      .help_es =
          "Resolución a la que se dibuja el juego. Más alta se ve más nítida y cuesta más GPU. El valor por defecto es automático: 1440p con GPU dedicada, 720p con integrada.",
      .choices = {
          C("1", "720p (original)", "720p (original)"),
          C("2", "1440p"),
          C("3", "2160p (4K)"),
      }});
  out.push_back(Setting{
      .id = "upscaler",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kNoDlss,
      .label_en = "Upscaler",
      .label_es = "Reescalador",
      .help_en =
          "Temporal upscaling from the internal resolution to your screen. Lower the internal "
          "resolution to give it room.",
      .help_es =
          "Reescalado temporal de la resolución interna a tu pantalla. Baja la resolución interna "
          "para que tenga margen.",
      .choices = {
          C("off", "Off", "Apagado"),
          C("fsr3", "AMD FSR 3.1"),
          C("fsr4", "AMD FSR 4 (Radeon RX 6000/7000/9000)"),
      }});
  out.push_back(Setting{
      .id = "gow2_frame_generation",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .label_en = "Frame generation",
      .label_es = "Generación de cuadros",
      .help_en = "Doubles the displayed frame rate and needs the FSR 3.1 or FSR 4 upscaler. Uses FSR 4 "
                 "frame generation when the driver offers it for this GPU, FSR 3 otherwise.",
      .help_es = "Duplica los FPS mostrados y necesita el reescalador FSR 3.1 o FSR 4. Usa la generación "
                 "de FSR 4 cuando el driver la ofrece para esta GPU y FSR 3 si no.",
      .choices = {
          C("off", "Off", "Apagado"),
          C("fsr3", "FSR (4 or 3)", "FSR (4 o 3)"),
      }});
  out.push_back(Setting{
      .id = "upscaler_dlss",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kDlss,
      .label_en = "Upscaler",
      .label_es = "Reescalador",
      .help_en =
          "Temporal upscaling from the internal resolution to your screen. Lower the internal "
          "resolution to give it room.",
      .help_es =
          "Reescalado temporal de la resolución interna a tu pantalla. Baja la resolución interna "
          "para que tenga margen.",
      .choices = {
          C("off", "Off", "Apagado"),
          C("fsr3", "AMD FSR 3.1"),
          C("fsr4", "AMD FSR 4 (Radeon RX 6000/7000/9000)"),
          C("dlss", "NVIDIA DLSS"),
      }});
  out.push_back(Setting{
      .id = "upscale_ratio",
      .tab = Tab::kGraphics,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Upscaling",
      .label_es = "Reescalado",
      .help_en = "The upscaler's quality follows the ratio between the internal resolution and the screen.",
      .help_es =
          "La calidad del reescalador depende de la relación entre la resolución interna y la pantalla.",
      .visible_if_id = "upscaler",
      .visible_if_value = "!off"});
  out.push_back(Setting{
      .id = "gow2_nr",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kNeuralFilter,
      .label_en = "Neural filter (experimental)",
      .label_es = "Filtro neuronal (experimental)",
      .help_en =
          "Runs the neural network you installed in the nr folder before the upscaler: more material "
          "detail (stone, paint, metal) with a natural look. Costs GPU time; needs Direct3D 12 and "
          "FSR 4 or DLSS.",
      .help_es =
          "Ejecuta la red neuronal que instalaste en la carpeta nr antes del reescalador: más detalle "
          "de materiales (piedra, pintura, metal) con un aspecto natural. Cuesta GPU; necesita "
          "Direct3D 12 y FSR 4 o DLSS."});
  out.push_back(Setting{
      .id = "gow2_nr_intensity",
      .tab = Tab::kGraphics,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kNeuralFilter,
      .label_en = "Neural filter strength",
      .label_es = "Intensidad del filtro neuronal",
      .help_en = "1 looks natural; 1.5 adds more detail; 2 can look gritty.",
      .help_es = "1 se ve natural; 1,5 añade más detalle; 2 puede verse con grano.",
      .min = 0.5,
      .max = 2.0,
      .step = 0.25,
      .decimals = 2,
      .unit = "x",
      .visible_if_id = "gow2_nr",
      .visible_if_value = "true"});
  out.push_back(Setting{
      .id = "gow2_nr_small",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kNeuralFilter,
      .label_en = "Lighter neural network",
      .label_es = "Red neuronal liviana",
      .help_en = "A smaller network: about half the effect for less GPU time.",
      .help_es = "Una red más pequeña: cerca de la mitad del efecto por menos GPU.",
      .visible_if_id = "gow2_nr",
      .visible_if_value = "true"});
  out.push_back(Setting{
      .id = "gow2_nr_gpu",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kNeuralFilter,
      .label_en = "Neural filter GPU",
      .label_es = "GPU del filtro neuronal",
      .help_en =
          "Runs the neural network on a second AMD graphics card (RDNA 3 or RDNA 4) while the game "
          "renders on this one. The filter's input and result cross the PCIe bus on every job, and "
          "the bridge must be built for that card's architecture. Use this when the game's GPU is "
          "the bottleneck.",
      .help_es =
          "Ejecuta la red neuronal en una segunda tarjeta gráfica AMD (RDNA 3 o RDNA 4) mientras el "
          "juego se dibuja en esta. La entrada y el resultado del filtro cruzan el bus PCIe en cada "
          "trabajo, y el puente debe estar compilado para la arquitectura de esa tarjeta. Úsalo "
          "cuando la GPU del juego sea el cuello de botella.",
      .choices = {
          C("game", "Game's GPU", "GPU del juego"),
          C("other", "Second GPU", "Segunda GPU"),
      },
      .visible_if_id = "gow2_nr",
      .visible_if_value = "true"});
  out.push_back(Setting{
      .id = "gow2_nr_sweet_spot",
      .tab = Tab::kGraphics,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kNeuralFilter,
      .label_en = "Apply the neural filter sweet spot",
      .label_es = "Aplicar el punto fino del filtro neuronal",
      .help_en = "Sets the upscaler, frame generation, neural filter and frame pacing to the measured balance: FSR 4, the lighter network at strength 1, VSync on with no frame rate limit so every frame lands on a display refresh, and frame generation off because the game already fills the refresh rate. Turn frame generation on only if your frame rate stays below the refresh rate. Frame generation needs a restart.",
      .help_es = "Ajusta el reescalador, la generación de cuadros, el filtro neuronal y el ritmo de cuadros al equilibrio medido: FSR 4, la red liviana con intensidad 1, sincronización vertical activa y sin límite de FPS para que cada cuadro caiga en un refresco de la pantalla, y la generación de cuadros apagada porque el juego ya llena la frecuencia de la pantalla. Activa la generación de cuadros solo si tus FPS quedan por debajo de la frecuencia. La generación de cuadros requiere reiniciar."});
  out.push_back(Setting{
      .id = "present_effect",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .need = Need::kFidelityFx,
      .label_en = "Final image filter",
      .label_es = "Filtro de imagen final",
      .help_en = "Filter used to fit the finished image to the screen.",
      .help_es = "Filtro con el que la imagen terminada se ajusta a la pantalla.",
      .choices = {
          C("bilinear", "Standard (bilinear)", "Estándar (bilineal)"),
          C("fsr", "AMD FSR 1"),
          C("cas", "AMD CAS sharpening", "Nitidez AMD CAS"),
      }});
  out.push_back(Setting{
      .id = "present_effect_android",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAndroid | kLinux,
      .label_en = "Final image filter",
      .label_es = "Filtro de imagen final",
      .help_en = "Filter used to fit the finished image to the screen.",
      .help_es = "Filtro con el que la imagen terminada se ajusta a la pantalla.",
      .choices = {
          C("bilinear", "Standard (bilinear)", "Estándar (bilineal)"),
          C("fsr", "AMD FSR 1"),
          C("cas", "AMD CAS sharpening", "Nitidez AMD CAS"),
          C("sgsr", "Snapdragon GSR"),
      }});
  out.push_back(Setting{
      .id = "present_fsr_sharpness_reduction",
      .tab = Tab::kGraphics,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "FSR 1 softening",
      .label_es = "Suavizado de FSR 1",
      .help_en = "0 is the sharpest.",
      .help_es = "0 es lo más nítido.",
      .min = 0,
      .max = 2,
      .step = 0.1,
      .decimals = 1,
      .visible_if_id = "present_effect",
      .visible_if_value = "fsr"});
  out.push_back(Setting{
      .id = "present_cas_additional_sharpness",
      .tab = Tab::kGraphics,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "CAS sharpness",
      .label_es = "Nitidez de CAS",
      .help_en = "Extra sharpening on top of CAS.",
      .help_es = "Nitidez extra sobre CAS.",
      .min = 0,
      .max = 1,
      .step = 0.05,
      .decimals = 2,
      .visible_if_id = "present_effect",
      .visible_if_value = "cas"});
  out.push_back(Setting{
      .id = "present_dither",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Dithering",
      .label_es = "Tramado (dithering)",
      .help_en = "Hides colour banding in smoke, sky and dark corridors.",
      .help_es = "Disimula las bandas de color en humo, cielo y pasillos oscuros."});
  out.push_back(Setting{
      .id = "anisotropic_override",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kNextLevel,
      .platforms = kAllPlatforms,
      .label_en = "Anisotropic filtering",
      .label_es = "Filtrado anisotrópico",
      .help_en = "Keeps floors and walls sharp at steep angles. The default is automatic: 8x on a dedicated GPU, 2x on an integrated one.",
      .help_es = "Mantiene nítidos suelos y paredes vistos de lado. El valor por defecto es automático: 8x con GPU dedicada, 2x con integrada.",
      .choices = {
          C("-1", "Game default", "El del juego"),
          C("0", "Off", "Apagado"),
          C("1", "1x"),
          C("2", "2x"),
          C("3", "4x"),
          C("4", "8x"),
          C("5", "16x"),
      }});
  out.push_back(Setting{
      .id = "texture_memory",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Texture cache",
      .label_es = "Caché de texturas",
      .help_en =
          "Memory the runtime keeps for textures. More means less stutter when it fits in your GPU. "
          "Phones share it with the system: above Medium can stutter more.",
      .help_es =
          "Memoria que el runtime guarda para texturas. Más significa menos tirones si cabe en tu GPU. "
          "Los teléfonos la comparten con el sistema: por encima de Media puede dar más tirones.",
      .choices = {
          C("384/768", "Low (384 MB)", "Baja (384 MB)"),
          C("1024/2048", "Medium (1 GB)", "Media (1 GB)"),
          C("2048/4096", "High (2 GB)", "Alta (2 GB)"),
          C("4096/8192", "Very high (4 GB)", "Muy alta (4 GB)"),
      }});
}

struct QualityLabel {
  std::string_view key, en, es, help_en, help_es;
};

constexpr QualityLabel kQualityLabels[] = {
    {"LightEnvironmentShadows", "Object shadows", "Sombras de objetos", "Shadows from characters and movable objects.", "Sombras de personajes y objetos móviles."},
    {"DynamicShadows", "Dynamic shadows", "Sombras dinámicas", "Shadows that move with lights and objects.", "Sombras que se mueven con las luces y los objetos."},
    {"DynamicLights", "Dynamic lights", "Luces dinámicas", "Lighting from moving and changing light sources.", "Iluminación de fuentes de luz móviles y cambiantes."},
    {"CompositeDynamicLights", "Composite dynamic lights", "Luces dinámicas combinadas", "Combines dynamic lights for cheaper object lighting.", "Combina luces dinámicas para iluminar objetos con menor coste."},
    {"Bloom", "Bloom", "Resplandor", "Glow around bright lights and highlights.", "Resplandor alrededor de luces y reflejos brillantes."},
    {"UseHighQualityBloom", "High quality bloom", "Resplandor de alta calidad", "Uses the higher quality bloom filter.", "Usa el filtro de resplandor de mayor calidad."},
    {"MotionBlur", "Motion blur", "Desenfoque de movimiento", "Blurs movement to soften rapid motion.", "Desenfoca los movimientos rápidos."},
    {"DepthOfField", "Depth of field", "Profundidad de campo", "Blurs objects outside the camera's focus.", "Desenfoca los objetos fuera del foco de la cámara."},
    {"AmbientOcclusion", "Ambient occlusion", "Oclusión ambiental", "Adds contact shading in corners and creases.", "Añade sombras de contacto en rincones y pliegues."},
    {"LensFlares", "Lens flares", "Destellos de lente", "Camera glare from bright light sources.", "Destellos de cámara de las fuentes de luz brillantes."},
    {"Distortion", "Distortion", "Distorsión", "Heat haze and other screen distortion effects.", "Ondas de calor y otros efectos de distorsión de pantalla."},
    {"StaticDecals", "Static decals", "Calcomanías estáticas", "Surface details such as stains and marks on scenery.", "Detalles como manchas y marcas sobre el escenario."},
    {"DynamicDecals", "Dynamic decals", "Calcomanías dinámicas", "Runtime surface marks such as bullet impacts.", "Marcas creadas durante el juego, como impactos de bala."},
    {"FogVolumes", "Fog volumes", "Volúmenes de niebla", "Local fog volumes used by the game's environments.", "Volúmenes locales de niebla de los escenarios."},
    {"SpeedTreeLeaves", "Tree leaves", "Hojas de árboles", "Draws leaves on SpeedTree vegetation.", "Dibuja las hojas de la vegetación SpeedTree."},
    {"SpeedTreeFronds", "Tree fronds", "Frondas de árboles", "Draws fronds on SpeedTree vegetation.", "Dibuja las frondas de la vegetación SpeedTree."},
    {"ShadowFilterQualityBias", "Shadow filter bias", "Sesgo del filtro de sombras", "Biases the game's shadow filter quality; lower is cheaper.", "Ajusta la calidad del filtro de sombras; menos cuesta menos."},
    {"DetailMode", "World detail", "Detalle del mundo", "Controls detail objects; higher draws more detail.", "Controla los objetos de detalle; más alto dibuja más detalle."},
    {"SkeletalMeshLODBias", "Character LOD bias", "Sesgo de detalle de personajes", "Higher values use simpler character meshes sooner.", "Valores mayores usan antes modelos de personajes más simples."},
    {"ParticleLODBias", "Particle LOD bias", "Sesgo de detalle de partículas", "Higher values use simpler particle effects sooner.", "Valores mayores usan antes efectos de partículas más simples."},
    {"FoliageDrawRadiusMultiplier", "Foliage draw radius", "Radio de dibujado de vegetación", "Scales how far foliage is drawn; higher costs more.", "Escala la distancia de dibujado de vegetación; más alto cuesta más."},
    {"MaxShadowResolution", "Maximum shadow resolution", "Resolución máxima de sombras", "Caps shadow map resolution; higher gives sharper shadows.", "Limita la resolución de sombras; más alto da sombras más nítidas."},
    {"ShadowTexelsPerPixel", "Shadow texels per pixel", "Texeles de sombra por píxel", "Shadow detail relative to screen pixels; higher costs more.", "Detalle de sombras relativo a los píxeles; más alto cuesta más."},
    {"DecalCullDistanceScale", "Decal draw distance", "Distancia de dibujado de calcomanías", "Scales how far surface marks remain visible.", "Escala la distancia a la que siguen visibles las marcas."},
};

std::vector<Choice> QualityChoices(const graphics_quality::Setting& setting) {
  std::vector<Choice> choices{C("auto", "Auto (retail on PC)", "Auto (original en PC)")};
  for (const auto value : setting.choices) {
    if (value == "auto") continue;
    if (value == "on") choices.push_back(C(value, "On", "Encendido"));
    else if (value == "off") choices.push_back(C(value, "Off", "Apagado"));
    else choices.push_back(V(value));
  }
  return choices;
}

void AddGraphicsQuality(std::vector<Setting>& out) {
  out.push_back(Setting{.id = "game_quality_group", .tab = Tab::kGraphics,
      .kind = Kind::kInfo, .label_en = "Game quality", .label_es = "Calidad del juego"});
  out.push_back(Setting{.id = "gow2_gfx_preset", .tab = Tab::kGraphics,
      .kind = Kind::kChoice, .apply = Apply::kRestart,
      .label_en = "Quality preset", .label_es = "Preajuste de calidad",
      .help_en = "Sets game quality together; individual changes show Custom. Restart required. Raw engine settings take priority.",
      .help_es = "Ajusta la calidad en conjunto; los cambios individuales muestran Personalizado. Requiere reiniciar. Los ajustes del motor tienen prioridad.",
      .choices = {C("low", "Low", "Bajo"), C("medium", "Medium", "Medio"),
                  C("high", "High (retail)", "Alto (original)"), C("custom", "Custom", "Personalizado")}});
  out.push_back(Setting{.id = "gow2_render_scale", .tab = Tab::kGraphics,
      .kind = Kind::kChoice, .apply = Apply::kRestart,
      .label_en = "Render scale", .label_es = "Escala de render",
      .help_en = "Draws the 3D scene below the screen resolution and scales it up: lower is faster and softer. Phones default to 75 %. Restart required.",
      .help_es = "Dibuja la escena 3D por debajo de la resolución de pantalla y la reescala: más bajo es más rápido y más blando. En teléfonos el valor por defecto es 75 %. Requiere reiniciar.",
      .choices = {C("100", "100 % (native)", "100 % (nativa)"), C("85", "85 %", "85 %"), C("75", "75 %", "75 %"), C("50", "50 %", "50 %")}});
  for (const auto& setting : graphics_quality::Settings()) {
    for (const auto& label : kQualityLabels) {
      if (label.key != setting.key) continue;
      out.push_back(Setting{.id = setting.id, .tab = Tab::kGraphics,
          .kind = Kind::kChoice, .apply = Apply::kRestart,
          .label_en = label.en, .label_es = label.es,
          .help_en = label.help_en, .help_es = label.help_es,
          .choices = QualityChoices(setting)});
      break;
    }
  }
}

void AddGraphicsPatches(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "gow2_black_shading_fix",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Character lighting fix",
      .label_es = "Arreglo de luz en personajes",
      .help_en = "Community patch: correct lighting on characters.",
      .help_es = "Parche de la comunidad: luz correcta en los personajes."});
  out.push_back(Setting{
      .id = "gow2_texture_streaming_fix",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Bigger texture pool",
      .label_es = "Más memoria de texturas del juego",
      .help_en = "Community patch: less texture pop-in.",
      .help_es = "Parche de la comunidad: menos texturas que aparecen tarde."});
  out.push_back(Setting{
      .id = "gow2_aniso16",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "16x filtering patch",
      .label_es = "Parche de filtrado 16x",
      .help_en = "Community patch: 16x anisotropic filtering in the game's own sampler setup.",
      .help_es =
          "Parche de la comunidad: filtrado anisotrópico 16x en la configuración del propio juego."});
  out.push_back(Setting{
      .id = "gow2_ao_upscaling_fix",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Ambient occlusion fix",
      .label_es = "Arreglo de oclusión ambiental",
      .help_en = "Community patch: ambient occlusion without checkerboard artifacts above 720p.",
      .help_es =
          "Parche de la comunidad: oclusión ambiental sin cuadriculado por encima de 720p."});
  out.push_back(Setting{
      .id = "gow2_dof_upscaling_fix",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Depth of field fix",
      .label_es = "Arreglo de profundidad de campo",
      .help_en = "Community patch: depth of field without blur artifacts above 720p.",
      .help_es =
          "Parche de la comunidad: profundidad de campo sin artefactos por encima de 720p."});
  out.push_back(Setting{
      .id = "gow2_texture_pack",
      .tab = Tab::kGraphics,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .dynamic_choices = true,
      .label_en = "Texture pack",
      .label_es = "Pack de texturas",
      .help_en = "Pick a folder from texture_packs next to the game (each pack holds 4D53082D\\replace). "
                 "Off uses the game's own textures.",
      .help_es = "Elige una carpeta de texture_packs junto al juego (cada pack trae 4D53082D\\replace). "
                 "Desactivado usa las texturas del juego."});
  out.push_back(Setting{
      .id = "gow2_adaptive_precache",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .label_en = "Texture preloading",
      .label_es = "Precarga de texturas",
      .help_en = "Prepares recently used texture-pack data before play to reduce some first-use stalls. "
                 "Uses extra system RAM and can lengthen startup; does not compile shaders. "
                 "Direct3D 12 texture packs only. Restart to apply.",
      .help_es = "Prepara datos de texturas usados recientemente antes de jugar para reducir algunas pausas. "
                 "Usa RAM adicional y puede alargar el inicio; no compila shaders. "
                 "Solo packs de texturas con Direct3D 12. Reinicia para aplicar.",
      .visible_if_id = "gpu_backend",
      .visible_if_value = "!vulkan"});
  out.push_back(Setting{
      .id = "gow2_precache_budget_mb",
      .tab = Tab::kGraphics,
      .kind = Kind::kNumber,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .advanced = true,
      .label_en = "Preloading memory budget",
      .label_es = "Presupuesto de memoria de precarga",
      .help_en = "Extra system RAM allowed for prepared texture data when Texture preloading is on. "
                 "Separate from the GPU texture cache; not a limit on total game memory. "
                 "The runtime may use less when free RAM is low. Restart to apply.",
      .help_es = "RAM adicional permitida para datos preparados cuando la precarga está activada. "
                 "Es independiente de la caché de la GPU; no limita la memoria total del juego. "
                 "Puede usar menos si queda poca RAM libre. Reinicia para aplicar.",
      .disabled_help_en = "Enable Texture preloading to change this budget.",
      .disabled_help_es = "Activa Precarga de texturas para cambiar este presupuesto.",
      .min = 64,
      .max = 3072,
      .step = 64,
      .unit = " MiB",
      .visible_if_id = "gpu_backend",
      .visible_if_value = "!vulkan"});
  out.push_back(Setting{
      .id = "gow2_precache_startup_ms",
      .tab = Tab::kGraphics,
      .kind = Kind::kNumber,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .advanced = true,
      .label_en = "Preloading startup budget",
      .label_es = "Presupuesto de tiempo de precarga",
      .help_en = "Time allowed to prepare texture data when Texture preloading is on. "
                 "Checked between files: one slow read can exceed this budget. "
                 "Higher values can prepare more data but delay startup. Restart to apply.",
      .help_es = "Tiempo para preparar texturas cuando la precarga está activada. "
                 "Se comprueba entre archivos: una lectura lenta puede superar el presupuesto. "
                 "Un valor mayor puede preparar más datos, pero retrasa el inicio. Reinicia para aplicar.",
      .disabled_help_en = "Enable Texture preloading to change this budget.",
      .disabled_help_es = "Activa Precarga de texturas para cambiar este presupuesto.",
      .min = 100,
      .max = 10000,
      .step = 100,
      .decimals = 1,
      .display_scale = 0.001,
      .unit = " s",
      .visible_if_id = "gpu_backend",
      .visible_if_value = "!vulkan"});
  out.push_back(Setting{
      .id = "texture_replace_skip_ui",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Keep original menus and text",
      .label_es = "Menús y textos originales",
      .help_en = "Texture packs and mods leave menus, HUD and text as they are (experimental: textures "
                 "without mip maps count as UI). Direct3D 12 only.",
      .help_es = "Los packs de texturas y los mods dejan menús, HUD y textos como están (experimental: las "
                 "texturas sin mip maps cuentan como interfaz). Solo Direct3D 12."});
  out.push_back(Setting{
      .id = "gow2_open_texture_packs",
      .tab = Tab::kGraphics,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Open texture packs folder",
      .label_es = "Abrir carpeta de packs de texturas",
      .help_en = "Creates texture_packs next to the game and opens it. Put each pack in its own folder there; "
                 "it shows up in Texture pack after you reopen Options.",
      .help_es = "Crea texture_packs junto al juego y la abre. Pon cada pack en su propia carpeta; aparece en "
                 "Pack de texturas al reabrir Opciones."});
  out.push_back(Setting{
      .id = "gow2_build_texture_pack",
      .tab = Tab::kGraphics,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Build texture pack",
      .label_es = "Crear pack de texturas",
      .help_en = "Upscales the textures you dumped (Dump textures, then play the parts you want) with Real-ESRGAN "
                 "on your GPU and writes a pack to texture_packs. 2x needs about 4 times the textures' video "
                 "memory; 4x about 16 times. It can take a while; you can keep it running in the launcher.",
      .help_es = "Escala con Real-ESRGAN en tu GPU las texturas que volcaste (Volcar texturas y luego jugar las "
                 "partes que quieras) y escribe un pack en texture_packs. 2x necesita cerca de 4 veces la memoria "
                 "de video de las texturas; 4x cerca de 16. Puede tardar; puedes dejarlo corriendo en el launcher.",
      .disabled_help_en = "The tools are missing: tools\\texconv and tools\\realesrgan next to gow2.exe come in "
                          "the release zip (a source build gets them from scripts\\package.ps1).",
      .disabled_help_es = "Faltan las herramientas: tools\\texconv y tools\\realesrgan junto a gow2.exe vienen en "
                          "el zip de la versión (una compilación propia las saca de scripts\\package.ps1)."});
  out.push_back(Setting{
      .id = "texture_dump",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .label_en = "Dump textures",
      .label_es = "Volcar texturas",
      .help_en = "Saves every new texture to textures\\4D53082D\\dump to make packs. Dump with Texture pack set "
                 "to Off so Build texture pack finds them.",
      .help_es = "Guarda cada textura nueva en textures\\4D53082D\\dump para hacer packs. Vuelca con Pack de "
                 "texturas en Desactivado para que Crear pack de texturas las encuentre."});
  out.push_back(Setting{
      .id = "gow2_android_sustained_performance",
      .tab = Tab::kGraphics,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAndroid,
      .label_en = "Sustained performance",
      .label_es = "Rendimiento sostenido",
      .help_en = "Asks Android for steady clocks: fewer drops when the phone is hot, a lower peak.",
      .help_es =
          "Le pide a Android relojes estables: menos caídas con el teléfono caliente, un pico más bajo."});
  out.push_back(Setting{
      .id = "gow2_system_settings",
      .tab = Tab::kGraphics,
      .kind = Kind::kText,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .advanced = true,
      .label_en = "Engine settings",
      .label_es = "Ajustes del motor",
      .help_en = "Overrides Game quality rows with raw [SystemSettings], e.g. LightEnvironmentShadows=0;DynamicShadows=0.",
      .help_es =
          "Sobrescribe Calidad del juego con [SystemSettings], p. ej. LightEnvironmentShadows=0;DynamicShadows=0.",
      .max_length = 200});
}

void AddControls(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "mnk_mode",
      .tab = Tab::kControls,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Keyboard and mouse",
      .label_es = "Teclado y mouse",
      .help_en = "Plays with keyboard and mouse; a controller still works at the same time.",
      .help_es = "Juega con teclado y mouse; un mando sigue funcionando a la vez."});
  out.push_back(Setting{
      .id = "gow2_mouse_aim",
      .tab = Tab::kControls,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Native mouse aim",
      .label_es = "Puntería nativa con mouse",
      .help_en =
          "Mouse look through the game's own PC mouse axes, with no stick dead zone. Off: the mouse "
          "acts as a right stick.",
      .help_es =
          "La cámara usa los ejes de mouse de PC del propio juego, sin zona muerta. Apagado: el mouse "
          "actúa como stick derecho."});
  out.push_back(Setting{
      .id = "gow2_mouse_scale",
      .tab = Tab::kControls,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .need = Need::kNativeMouse,
      .label_en = "Mouse sensitivity",
      .label_es = "Sensibilidad del mouse",
      .help_en = "How far the camera turns per mouse movement.",
      .help_es = "Cuánto gira la cámara por movimiento del mouse.",
      .min = 0.05,
      .max = 10,
      .step = 0.05,
      .decimals = 2,
      .unit = "x"});
  out.push_back(Setting{
      .id = "gow2_gyro",
      .tab = Tab::kControls,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Gyro aiming",
      .label_es = "Apuntar con giroscopio",
      .help_en =
          "Move the camera by turning the controller (DualSense, DualShock 4, Switch Pro and others) "
          "or, on Android, the phone. While aiming = only while holding the left trigger.",
      .help_es =
          "Mueve la cámara al girar el mando (DualSense, DualShock 4, Switch Pro y otros) o, en "
          "Android, el teléfono. Al apuntar = solo mientras mantienes apretado el gatillo izquierdo.",
      .choices = {
          C("off", "Off", "Apagado"),
          C("aim", "While aiming", "Al apuntar"),
          C("always", "Always", "Siempre"),
      }});
  out.push_back(Setting{
      .id = "gow2_gyro_sensitivity",
      .tab = Tab::kControls,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Gyro sensitivity",
      .label_es = "Sensibilidad del giroscopio",
      .help_en = "How far the camera turns per gyroscope movement.",
      .help_es = "Cuánto gira la cámara por movimiento del giroscopio.",
      .min = 0.1,
      .max = 5.0,
      .step = 0.1,
      .decimals = 1,
      .unit = "x"});
  out.push_back(Setting{
      .id = "gow2_gyro_invert_x",
      .tab = Tab::kControls,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Invert gyro horizontal",
      .label_es = "Invertir giroscopio horizontal",
      .help_en = "Turning the controller left looks right.",
      .help_es = "Girar el mando a la izquierda mira a la derecha."});
  out.push_back(Setting{
      .id = "gow2_gyro_invert_y",
      .tab = Tab::kControls,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Invert gyro vertical",
      .label_es = "Invertir giroscopio vertical",
      .help_en = "Tilting the top of the controller toward you looks down.",
      .help_es = "Inclinar la parte de arriba del mando hacia ti mira hacia abajo."});
  out.push_back(Setting{
      .id = "mnk_sensitivity",
      .tab = Tab::kControls,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .need = Need::kNoNativeMouse,
      .label_en = "Mouse sensitivity",
      .label_es = "Sensibilidad del mouse",
      .help_en = "How far the camera turns per mouse movement.",
      .help_es = "Cuánto gira la cámara por movimiento del mouse.",
      .min = 0.05,
      .max = 10,
      .step = 0.05,
      .decimals = 2,
      .unit = "x"});
  out.push_back(Setting{
      .id = "gow2_mouse_invert_y",
      .tab = Tab::kControls,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .need = Need::kNativeMouse,
      .label_en = "Invert mouse Y",
      .label_es = "Invertir eje Y del mouse",
      .help_en = "Moving the mouse forward looks down.",
      .help_es = "Mover el mouse hacia adelante mira hacia abajo."});
  out.push_back(Setting{
      .id = "gow2_mouse_aim_assist",
      .tab = Tab::kControls,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .need = Need::kNativeMouse,
      .label_en = "Aim assist with the mouse",
      .label_es = "Asistencia de puntería con mouse",
      .help_en = "Keeps the game's aim friction and magnetism for the mouse too.",
      .help_es = "Mantiene la fricción y el magnetismo de puntería del juego también con mouse."});
  out.push_back(Setting{
      .id = "gow2_prompts",
      .tab = Tab::kControls,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Button prompts",
      .label_es = "Indicaciones de botones",
      .help_en =
          "Which buttons the prompts show. Automatic follows the device you used last: keyboard and mouse, "
          "an Xbox controller or a PlayStation controller. PlayStation buttons need the keycap pack.",
      .help_es =
          "Qué botones muestran las indicaciones. Automático sigue el último dispositivo que usaste: teclado "
          "y mouse, un mando de Xbox o uno de PlayStation. Los botones de PlayStation necesitan el paquete "
          "de teclas.",
      .choices = {
          C("auto", "Automatic (last device used)", "Automático (último dispositivo usado)"),
          C("keyboard", "Keyboard keys", "Teclas"),
          C("controller", "Xbox buttons", "Botones de Xbox"),
#if !defined(__ANDROID__)
          C("playstation", "PlayStation buttons", "Botones de PlayStation"),
#endif
      }});
  out.push_back(Setting{
      .id = "gow2_keycaps",
      .tab = Tab::kControls,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kWindows,
      .label_en = "Keycap pictures",
      .label_es = "Imágenes de teclas",
      .help_en = "Shows the keys as keycaps (needs the pack from scripts/build-keycaps.ps1) instead of text.",
      .help_es = "Muestra las teclas como teclas dibujadas (necesita el paquete de scripts/build-keycaps.ps1) en vez de texto."});
  out.push_back(Setting{
      .id = "pad_right_stick_deadzone",
      .tab = Tab::kControls,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Controller look dead zone",
      .label_es = "Zona muerta del stick derecho",
      .help_en = "Ignores small right-stick movements. Raise it if the camera drifts.",
      .help_es = "Ignora movimientos pequeños del stick derecho. Súbela si la cámara se mueve sola.",
      .min = 0,
      .max = 0.9,
      .step = 0.05,
      .decimals = 2});
  out.push_back(Setting{
      .id = "keybindings",
      .tab = Tab::kControls,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Key bindings",
      .label_es = "Asignación de teclas",
      .help_en = "Change the key for each action.",
      .help_es = "Cambia la tecla de cada acción."});
  out.push_back(Setting{
      .id = "pad_buttons",
      .tab = Tab::kControls,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Controller buttons",
      .label_es = "Botones del mando",
      .help_en = "Choose which controller button presses each of the game's buttons.",
      .help_es = "Elige qué botón del mando pulsa cada botón del juego."});
  out.push_back(Setting{
      .id = "controller_layout",
      .tab = Tab::kControls,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Controller layout",
      .label_es = "Disposición del mando",
      .help_en = "Controller button layouts are in the game's own Options > Controller.",
      .help_es = "Las disposiciones de botones del mando están en Opciones > Mando del propio juego."});
}

void AddKeybind(std::vector<Setting>& out, std::string_view id, std::string_view en,
                std::string_view es) {
  out.push_back(Setting{
      .id = id,
      .tab = Tab::kControls,
      .page = Page::kKeybinds,
      .kind = Kind::kKeybind,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = en,
      .label_es = es,
      .help_en =
          "Accept, then press the new key. It works at once, in a level too. Default restores the "
          "original keys. Menu prompts update after a restart.",
      .help_es =
          "Acepta y pulsa la nueva tecla. Funciona al instante, también en un nivel. Predeterminado "
          "restaura las teclas originales. Las indicaciones de los menús cambian al reiniciar."});
}

void AddKeybinds(std::vector<Setting>& out) {
  AddKeybind(out, "keybind_lstick_up", "Move forward", "Avanzar");
  AddKeybind(out, "keybind_lstick_down", "Move back", "Retroceder");
  AddKeybind(out, "keybind_lstick_left", "Move left", "Moverse a la izquierda");
  AddKeybind(out, "keybind_lstick_right", "Move right", "Moverse a la derecha");
  AddKeybind(out, "keybind_rstick_up", "Look up", "Mirar arriba");
  AddKeybind(out, "keybind_rstick_down", "Look down", "Mirar abajo");
  AddKeybind(out, "keybind_rstick_left", "Look left", "Mirar a la izquierda");
  AddKeybind(out, "keybind_rstick_right", "Look right", "Mirar a la derecha");
  AddKeybind(out, "keybind_right_trigger", "Fire", "Disparar");
  AddKeybind(out, "keybind_left_trigger", "Aim", "Apuntar");
  AddKeybind(out, "keybind_a", "Cover, run, roll", "Cobertura, correr, rodar");
  AddKeybind(out, "keybind_b", "Melee, chainsaw", "Golpe, motosierra");
  AddKeybind(out, "keybind_x", "Use, pick up, revive", "Usar, recoger, revivir");
  AddKeybind(out, "keybind_y", "Point of interest", "Punto de interés");
  AddKeybind(out, "keybind_right_shoulder", "Reload", "Recargar");
  AddKeybind(out, "keybind_left_shoulder", "Tactical display", "Pantalla táctica");
  AddKeybind(out, "keybind_rstick_press", "Zoom", "Zoom");
  AddKeybind(out, "keybind_lstick_press", "Left stick click", "Clic del stick izquierdo");
  AddKeybind(out, "keybind_dpad_up", "Weapon 1", "Arma 1");
  AddKeybind(out, "keybind_dpad_right", "Weapon 2", "Arma 2");
  AddKeybind(out, "keybind_dpad_down", "Weapon 3", "Arma 3");
  AddKeybind(out, "keybind_dpad_left", "Weapon 4", "Arma 4");
  AddKeybind(out, "keybind_back", "Back", "Atrás");
  AddKeybind(out, "keybind_start", "Pause", "Pausa");
}

void AddPadButton(std::vector<Setting>& out, std::string_view id, std::string_view en,
                  std::string_view es) {
  out.push_back(Setting{
      .id = id,
      .tab = Tab::kControls,
      .page = Page::kPadButtons,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = en,
      .label_es = es,
      .help_en =
          "Which controller button presses this game button. The game's own Options > Controller still "
          "decides what it does. Default restores it; it works at once.",
      .help_es =
          "Qué botón del mando pulsa este botón del juego. Opciones > Mando del propio juego sigue "
          "decidiendo qué hace. Predeterminado lo restaura; funciona al instante.",
      .choices = {
          C("a", "A"),
          C("b", "B"),
          C("x", "X"),
          C("y", "Y"),
          C("lb", "LB"),
          C("rb", "RB"),
          C("back", "Back"),
          C("start", "Start"),
          C("ls", "Left stick click (LS)", "Clic del stick izquierdo (LS)"),
          C("rs", "Right stick click (RS)", "Clic del stick derecho (RS)"),
          C("dpad_up", "D-pad up", "Cruceta arriba"),
          C("dpad_down", "D-pad down", "Cruceta abajo"),
          C("dpad_left", "D-pad left", "Cruceta izquierda"),
          C("dpad_right", "D-pad right", "Cruceta derecha"),
          C("none", "None (off)", "Ninguno (apagado)"),
      }});
}

// The game's default layout, as the key binding rows name it.
void AddPadButtons(std::vector<Setting>& out) {
  AddPadButton(out, "pad_map_a", "A: cover, run, roll", "A: cobertura, correr, rodar");
  AddPadButton(out, "pad_map_b", "B: melee, chainsaw", "B: golpe, motosierra");
  AddPadButton(out, "pad_map_x", "X: use, pick up, revive", "X: usar, recoger, revivir");
  AddPadButton(out, "pad_map_y", "Y: point of interest", "Y: punto de interés");
  AddPadButton(out, "pad_map_lb", "LB: tactical display", "LB: pantalla táctica");
  AddPadButton(out, "pad_map_rb", "RB: reload", "RB: recargar");
  AddPadButton(out, "pad_map_back", "Back", "Back");
  AddPadButton(out, "pad_map_start", "Start: pause", "Start: pausa");
  AddPadButton(out, "pad_map_ls", "Left stick click (LS)", "Clic del stick izquierdo (LS)");
  AddPadButton(out, "pad_map_rs", "Right stick click (RS): zoom", "Clic del stick derecho (RS): zoom");
  AddPadButton(out, "pad_map_dpad_up", "D-pad up: weapon 1", "Cruceta arriba: arma 1");
  AddPadButton(out, "pad_map_dpad_down", "D-pad down: weapon 3", "Cruceta abajo: arma 3");
  AddPadButton(out, "pad_map_dpad_left", "D-pad left: weapon 4", "Cruceta izquierda: arma 4");
  AddPadButton(out, "pad_map_dpad_right", "D-pad right: weapon 2", "Cruceta derecha: arma 2");
}

void AddTouch(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "gow2_touch",
      .tab = Tab::kTouch,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAndroid,
      .label_en = "Touch controls",
      .label_es = "Controles táctiles",
      .help_en = "On-screen controls. Automatic shows them on a touchscreen.",
      .help_es = "Controles en pantalla. Automático los muestra si hay pantalla táctil.",
      .choices = {
          C("auto", "Automatic", "Automático"),
          C("on", "On", "Sí"),
          C("off", "Off", "No"),
      }});
  out.push_back(Setting{
      .id = "gow2_touch_opacity",
      .tab = Tab::kTouch,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAndroid,
      .need = Need::kTouch,
      .label_en = "Opacity",
      .label_es = "Opacidad",
      .help_en = "How visible the controls are.",
      .help_es = "Qué tan visibles son los controles.",
      .min = 0,
      .max = 1,
      .step = 0.05,
      .decimals = 0,
      .display_scale = 100,
      .unit = "%"});
  out.push_back(Setting{
      .id = "gow2_touch_scale",
      .tab = Tab::kTouch,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAndroid,
      .need = Need::kTouch,
      .label_en = "Size",
      .label_es = "Tamaño",
      .help_en = "Size of the on-screen controls.",
      .help_es = "Tamaño de los controles en pantalla.",
      .min = 0.5,
      .max = 2,
      .step = 0.05,
      .decimals = 2,
      .unit = "x"});
  out.push_back(Setting{
      .id = "gow2_touch_look_gain",
      .tab = Tab::kTouch,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAndroid,
      .need = Need::kTouch,
      .label_en = "Look sensitivity",
      .label_es = "Sensibilidad de la cámara",
      .help_en = "How fast dragging turns the camera.",
      .help_es = "Qué tan rápido gira la cámara al arrastrar.",
      .min = 0.1,
      .max = 5,
      .step = 0.1,
      .decimals = 1,
      .unit = "x"});
  out.push_back(Setting{
      .id = "gow2_touch_aim_toggle",
      .tab = Tab::kTouch,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAndroid,
      .need = Need::kTouch,
      .label_en = "Aim: tap to toggle",
      .label_es = "Apuntar: tocar para alternar",
      .help_en = "On: tap the aim button once to aim and again to stop. Off: hold it.",
      .help_es = "Sí: toca apuntar una vez para apuntar y otra para soltar. No: mantenlo pulsado."});
  out.push_back(Setting{
      .id = "gow2_touch_hide_seconds",
      .tab = Tab::kTouch,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAndroid,
      .need = Need::kTouch,
      .label_en = "Hide after keyboard or mouse",
      .label_es = "Ocultar al usar teclado o mouse",
      .help_en = "Seconds the controls stay hidden after a key or mouse input.",
      .help_es = "Segundos que los controles quedan ocultos tras usar teclado o mouse.",
      .min = 0,
      .max = 600,
      .step = 5,
      .decimals = 0,
      .unit = " s"});
}

void AddMultiplayer(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "user_name",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kText,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Your name",
      .label_es = "Tu nombre",
      .help_en = "The name other players see (up to 15 characters).",
      .help_es = "El nombre que ven los demás (hasta 15 caracteres).",
      .max_length = 15});
  out.push_back(Setting{
      .id = "net_link_active",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "System Link (LAN and internet)",
      .label_es = "System Link (LAN e internet)",
      .help_en = "Lets you host or join co-op over the network. Every player turns it on.",
      .help_es = "Permite alojar o unirse a co-op por red. Cada jugador lo activa."});
  out.push_back(Setting{
      .id = "gow2_coop_players",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Co-op players",
      .label_es = "Jugadores en co-op",
      .help_en = "Campaign co-op player cap. Every player must choose the same number. "
                 "5 to 10 players is experimental.",
      .help_es = "Tope de jugadores del co-op de campaña. Todos deben elegir el mismo número. "
                 "De 5 a 10 jugadores es experimental.",
      .choices = {
          C("2", "2 (original)"),
          C("3", "3"),
          C("4", "4"),
          C("8", "8"),
          C("10", "10"),
      }});
  out.push_back(Setting{
      .id = "local_users",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Split-screen players",
      .label_es = "Jugadores en pantalla dividida",
      .help_en =
          "Local players signed in for split-screen campaign co-op (Co-op Campaign > Split-screen): two at "
          "most, four with Four-player split-screen on (the start clamps the rest). Each extra player needs "
          "a controller. Three or four alone never turn System Link on; spawn patches use the larger of "
          "Co-op players and this number only when the four-player group applies. Applies on the next start.",
      .help_es =
          "Jugadores locales para la campaña cooperativa en pantalla dividida (Campaña cooperativa > "
          "Pantalla dividida): dos como máximo, cuatro con Pantalla dividida para cuatro jugadores activado "
          "(el arranque recorta el resto). Cada jugador extra necesita un mando. Tres o cuatro por sí solos "
          "nunca activan System Link; los parches de aparición usan el mayor entre Jugadores en co-op y este "
          "número solo cuando el grupo de cuatro jugadores se aplica. Se aplica al reiniciar.",
      .choices = {
          C("1", "1"),
          C("2", "2"),
          C("3", "3"),
          C("4", "4"),
      }});
  out.push_back(Setting{
      .id = "gow2_split4",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Four-player split-screen (experimental)",
      .label_es = "Pantalla dividida para cuatro jugadores (experimental)",
      .help_en =
          "Lifts the game's two signed-in player limit for split-screen (issue #35) so Split-screen "
          "players can be 3 or 4. When its group applies, spawn patches use the larger of Co-op players "
          "and that local count; otherwise Co-op players stays, and it never turns System Link on by "
          "itself. Experimental: HUD and spawning for players 3 and 4 may misbehave. "
          "Applies on the next start.",
      .help_es =
          "Levanta el límite del juego de dos jugadores en pantalla dividida (issue #35) para poder "
          "elegir 3 o 4 en Jugadores en pantalla dividida. Cuando su grupo se aplica, los parches de "
          "aparición usan el mayor entre Jugadores en co-op y esa cuenta local; si no, se conserva "
          "Jugadores en co-op, y nunca activa System Link por sí solo. Experimental: el HUD y la aparición "
          "de los jugadores 3 y 4 pueden fallar. Se aplica al reiniciar."});
  out.push_back(Setting{
      .id = "input_pad_first_user",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Keyboard is player 1",
      .label_es = "El teclado es el jugador 1",
      .help_en =
          "With split-screen, the keyboard and mouse play as player 1 and the first controller as "
          "player 2. Applies on the next start.",
      .help_es =
          "En pantalla dividida, teclado y ratón juegan como jugador 1 y el primer mando como "
          "jugador 2. Se aplica al reiniciar."});
  out.push_back(Setting{
      .id = "gow2_friendly_fire",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Friendly fire (co-op)",
      .label_es = "Fuego amigo (cooperativo)",
      .help_en =
          "Campaign co-op: players can hurt each other only while every player has this on. AI "
          "squadmates never take or deal friendly damage, and melee never targets a teammate.",
      .help_es =
          "Campaña cooperativa: los jugadores pueden herirse entre sí solo mientras todos lo tengan "
          "activado. Los compañeros de la IA nunca reciben ni causan daño amigo, y el cuerpo a "
          "cuerpo nunca apunta a un compañero."});
  out.push_back(Setting{
      .id = "coop_go_to_player1",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .need = Need::kGameRunning,
      .label_en = "Go to player 1",
      .label_es = "Ir con el jugador 1",
      .help_en = "Moves you next to player 1 if you got stuck. Campaign co-op only.",
      .help_es = "Te lleva junto al jugador 1 si quedaste atorado. Solo en campaña cooperativa."});
  out.push_back(Setting{
      .id = "bind_coop_go_to_player1",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kKeybind,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Key: go to player 1",
      .label_es = "Tecla: ir con el jugador 1",
      .help_en = "Accept, then press the key that moves you next to player 1. Campaign co-op only.",
      .help_es = "Acepta y pulsa la tecla que te lleva junto al jugador 1. Solo en campaña cooperativa."});
  out.push_back(Setting{
      .id = "gow2_coop_go_to_player1_pad",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Controller: go to player 1",
      .label_es = "Mando: ir con el jugador 1",
      .help_en = "Button combo that moves you next to player 1. Campaign co-op only.",
      .help_es = "Combinación de botones que te lleva junto al jugador 1. Solo en campaña cooperativa.",
      .choices = {
          C("none", "Off", "Apagado"),
          C("back_dpad_up", "Back + D-pad up", "Back + cruceta arriba"),
          C("back_dpad_down", "Back + D-pad down", "Back + cruceta abajo"),
          C("ls_rs", "Both stick clicks (LS + RS)", "Clic de ambos sticks (LS + RS)"),
      }});
  out.push_back(Setting{
      .id = "gow2_coop_extra_players_game_over",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Players 3+ dying ends the game",
      .label_es = "Si muere el jugador 3 o 4, termina la partida",
      .help_en =
          "Campaign co-op with 3 or more players: when player 3 or 4 dies the game is over for "
          "everyone, as with Marcus and Dom. Off: they come back next to a teammate. Every "
          "player must use the same value.",
      .help_es =
          "Campaña cooperativa con 3 o más jugadores: si muere el jugador 3 o 4 se acaba la "
          "partida para todos, como con Marcus y Dom. Apagado: reaparece junto a un compañero. "
          "Todos los jugadores deben usar el mismo valor."});
  out.push_back(Setting{
      .id = "coop_check",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .need = Need::kGameRunning,
      .label_en = "Co-op check code",
      .label_es = "Código de comprobación",
      .help_en =
          "With 3 or 4 players everyone must see the same code: same build and co-op settings.",
      .help_es =
          "Con 3 o 4 jugadores todos deben ver el mismo código: misma versión y ajustes de co-op."});
  out.push_back(Setting{
      .id = "net_peers",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kText,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Join a host (name or IP)",
      .label_es = "Unirse a un anfitrión (nombre o IP)",
      .help_en =
          "The address of the friend who hosts over the internet, e.g. gow2.example.com or "
          "203.0.113.7. Several: separate with commas. Empty on a LAN.",
      .help_es =
          "La dirección del amigo que aloja por internet, p. ej. gow2.example.com o 203.0.113.7. "
          "Varias: sepáralas con comas. Vacío en una LAN.",
      .max_length = 255});
  out.push_back(Setting{
      .id = "host_online",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kGameRunning,
      .label_en = "Host over the internet",
      .label_es = "Alojar por internet",
      .help_en = "Open the System Link ports on your routers (UPnP) and choose who may join.",
      .help_es = "Abre los puertos de System Link en tus routers (UPnP) y elige quién puede unirse."});
  out.push_back(Setting{
      .id = "net_local_ip",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kText,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .advanced = true,
      .label_en = "This device's LAN address",
      .label_es = "Dirección LAN de este equipo",
      .help_en = "Only when the automatic choice is wrong, e.g. 192.168.1.10/24.",
      .help_es = "Solo si la elección automática falla, p. ej. 192.168.1.10/24.",
      .max_length = 18});
  out.push_back(Setting{
      .id = "net_port_offset",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kNumber,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .advanced = true,
      .label_en = "Port offset",
      .label_es = "Desplazamiento de puertos",
      .help_en = "Every player needs the same value. The game's UDP 1000 becomes 1000 + this.",
      .help_es = "Todos los jugadores necesitan el mismo valor. El UDP 1000 del juego pasa a 1000 + este.",
      .min = 1024,
      .max = 64512,
      .step = 1000,
      .decimals = 0});
  out.push_back(Setting{
      .id = "net_beacon_gate",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .advanced = true,
      .label_en = "Co-op check",
      .label_es = "Comprobación de co-op",
      .help_en = "Hides campaigns whose co-op check code differs. Turn off only to diagnose.",
      .help_es = "Oculta campañas con otro código de comprobación. Apágalo solo para diagnosticar."});
  out.push_back(Setting{
      .id = "system_link_trace",
      .tab = Tab::kMultiplayer,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .advanced = true,
      .label_en = "Network log",
      .label_es = "Registro de red",
      .help_en = "Logs every network call ([netlink] lines).",
      .help_es = "Registra cada llamada de red (líneas [netlink])."});
}

void AddHost(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "host_status",
      .tab = Tab::kMultiplayer,
      .page = Page::kHost,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kGameRunning,
      .label_en = "Status",
      .label_es = "Estado",
      .help_en = "Whether the ports are open on your routers right now.",
      .help_es = "Si los puertos están abiertos ahora en tus routers."});
  out.push_back(Setting{
      .id = "gow2_host_lease_hours",
      .tab = Tab::kMultiplayer,
      .page = Page::kHost,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Keep open for",
      .label_es = "Mantener abierto",
      .help_en = "The routers close the ports by themselves after this time.",
      .help_es = "Los routers cierran los puertos solos pasado este tiempo.",
      .choices = {
          C("2", "2 h"),
          C("6", "6 h"),
          C("12", "12 h"),
          C("24", "24 h"),
      }});
  out.push_back(Setting{
      .id = "host_open",
      .tab = Tab::kMultiplayer,
      .page = Page::kHost,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kGameRunning,
      .label_en = "Open ports now",
      .label_es = "Abrir puertos ahora",
      .help_en =
          "Asks every UPnP router between this PC and the internet to forward UDP 14001 and 41000 here.",
      .help_es =
          "Pide a cada router UPnP entre este PC e internet que reenvíe aquí UDP 14001 y 41000."});
  out.push_back(Setting{
      .id = "host_close",
      .tab = Tab::kMultiplayer,
      .page = Page::kHost,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .need = Need::kGameRunning,
      .label_en = "Close ports",
      .label_es = "Cerrar puertos",
      .help_en = "Removes the port mappings this game made.",
      .help_es = "Quita los reenvíos de puertos que hizo el juego."});
  out.push_back(Setting{
      .id = "net_public_address",
      .tab = Tab::kMultiplayer,
      .page = Page::kHost,
      .kind = Kind::kText,
      .apply = Apply::kRestart,
      .platforms = kDesktop,
      .label_en = "Address friends use",
      .label_es = "Dirección para tus amigos",
      .help_en = "Your DNS name or public IP. Filled in when you open the ports and it is empty.",
      .help_es = "Tu nombre DNS o IP pública. Se llena al abrir los puertos si está vacía.",
      .max_length = 255});
  out.push_back(Setting{
      .id = "net_allow_peers",
      .tab = Tab::kMultiplayer,
      .page = Page::kHost,
      .kind = Kind::kText,
      .apply = Apply::kRestart,
      .platforms = kDesktop,
      .label_en = "Friends allowed",
      .label_es = "Amigos permitidos",
      .help_en =
          "Friends' public IPs or DNS names, comma-separated. Empty: only your LAN and the Join addresses. "
          "0.0.0.0/0: anyone who has your address.",
      .help_es =
          "IP públicas o nombres DNS de tus amigos, separados por comas. Vacío: solo tu LAN y las "
          "direcciones de Unirse. 0.0.0.0/0: cualquiera que tenga tu dirección.",
      .max_length = 255});
  out.push_back(Setting{
      .id = "gow2_host_close_on_exit",
      .tab = Tab::kMultiplayer,
      .page = Page::kHost,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Close ports when the game exits",
      .label_es = "Cerrar puertos al salir del juego",
      .help_en = "Some routers ignore the time limit; this closes them when you quit.",
      .help_es = "Algunos routers ignoran el límite de tiempo; esto los cierra al salir."});
}

void AddTexturePackBuilder(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "gow2_texture_build_scale",
      .tab = Tab::kGraphics,
      .page = Page::kTexturePackBuilder,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Scale",
      .label_es = "Escala",
      .help_en = "How much larger the textures get. Sides stop at 4096.",
      .help_es = "Cuánto más grandes quedan las texturas. Los lados llegan como mucho a 4096.",
      .choices = {
          C("2", "2x"),
          C("4", "4x"),
      }});
  out.push_back(Setting{
      .id = "gow2_texture_build_quality",
      .tab = Tab::kGraphics,
      .page = Page::kTexturePackBuilder,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Quality",
      .label_es = "Calidad",
      .help_en = "The compression of the new textures.",
      .help_es = "La compresión de las texturas nuevas.",
      .choices = {
          C("disc", "Same as the disc (smaller)", "Igual que el disco (más liviano)"),
          C("bc7", "BC7 (sharper, about 2x the memory)", "BC7 (más nítido, cerca del doble de memoria)"),
      }});
  out.push_back(Setting{
      .id = "texture_build_info",
      .tab = Tab::kGraphics,
      .page = Page::kTexturePackBuilder,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Dumped textures",
      .label_es = "Texturas volcadas"});
  out.push_back(Setting{
      .id = "texture_build_start",
      .tab = Tab::kGraphics,
      .page = Page::kTexturePackBuilder,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Start",
      .label_es = "Empezar",
      .help_en = "Builds the pack in the background. Only new dumps are added to a pack that already exists.",
      .help_es = "Crea el pack en segundo plano. A un pack que ya existe solo se le agregan los volcados nuevos."});
  out.push_back(Setting{
      .id = "texture_build_cancel",
      .tab = Tab::kGraphics,
      .page = Page::kTexturePackBuilder,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Cancel",
      .label_es = "Cancelar",
      .help_en = "Stops the build. The textures already written stay; Start goes on from there.",
      .help_es = "Detiene la creación. Las texturas ya escritas se quedan; Empezar sigue desde ahí."});
  out.push_back(Setting{
      .id = "texture_build_status",
      .tab = Tab::kGraphics,
      .page = Page::kTexturePackBuilder,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Status",
      .label_es = "Estado"});
}

void AddSaves(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "gow2_save_dir",
      .tab = Tab::kSaves,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .dynamic_choices = true,
      .label_en = "Save location",
      .label_es = "Ubicación de las partidas",
      .help_en = "Where saves, profile settings and achievements go. A cloud folder keeps them synced.",
      .help_es =
          "Dónde van las partidas, el perfil y los logros. Una carpeta en la nube las mantiene "
          "sincronizadas."});
  out.push_back(Setting{
      .id = "save_dir_browse",
      .tab = Tab::kSaves,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Choose a folder",
      .label_es = "Elegir una carpeta",
      .help_en = "Pick any folder, e.g. one inside OneDrive or Google Drive.",
      .help_es = "Elige cualquier carpeta, p. ej. una dentro de OneDrive o Google Drive."});
  out.push_back(Setting{
      .id = "gow2_save_dir_text",
      .tab = Tab::kSaves,
      .kind = Kind::kText,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .advanced = true,
      .label_en = "Folder path",
      .label_es = "Ruta de la carpeta",
      .help_en = "Typed path; %VARIABLES% work on Windows. Empty = default.",
      .help_es = "Ruta escrita; %VARIABLES% funcionan en Windows. Vacío = predeterminada.",
      .max_length = 260});
  out.push_back(Setting{
      .id = "save_dir_effective",
      .tab = Tab::kSaves,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Saves are in",
      .label_es = "Las partidas están en",
      .help_en = "The folder this session uses.",
      .help_es = "La carpeta que usa esta sesión."});
  out.push_back(Setting{
      .id = "save_open",
      .tab = Tab::kSaves,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kDesktop,
      .label_en = "Open the saves folder",
      .label_es = "Abrir la carpeta de partidas",
      .help_en = "Opens it in File Explorer.",
      .help_es = "La abre en el Explorador de archivos."});
  out.push_back(Setting{
      .id = "gow2_unlock_all_chapters",
      .tab = Tab::kSaves,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "All chapters and Insane unlocked",
      .label_es = "Todos los capítulos y Locura desbloqueados",
      .help_en =
          "Every act and chapter can be picked in Campaign, at every difficulty, and Insane can be "
          "picked without finishing the campaign first. Your saved progress is not changed.",
      .help_es =
          "Puedes elegir cualquier acto y capítulo en Campaña, en cualquier dificultad, y jugar en "
          "Locura sin terminar antes la campaña. Tu progreso guardado no cambia."});
}

void AddAudio(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "gow2_audio_volume",
      .tab = Tab::kAudio,
      .kind = Kind::kNumber,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Volume",
      .label_es = "Volumen",
      .help_en = "Master volume of the game.",
      .help_es = "Volumen general del juego.",
      .min = 0,
      .max = 100,
      .step = 5,
      .decimals = 0,
      .unit = "%"});
  out.push_back(Setting{
      .id = "audio_mute",
      .tab = Tab::kAudio,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Mute",
      .label_es = "Silenciar",
      .help_en = "Silences the game.",
      .help_es = "Silencia el juego."});
  out.push_back(Setting{
      .id = "audio_maxqframes",
      .tab = Tab::kAudio,
      .kind = Kind::kNumber,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .advanced = true,
      .label_en = "Audio buffer",
      .label_es = "Búfer de audio",
      .help_en = "Raise it if the sound crackles; lower adds less delay.",
      .help_es = "Súbelo si el sonido chasquea; más bajo agrega menos retardo.",
      .min = 4,
      .max = 64,
      .step = 1,
      .decimals = 0});
}

void AddSystem(std::vector<Setting>& out) {
  out.push_back(Setting{
      .id = "update_status",
      .tab = Tab::kSystem,
      .kind = Kind::kInfo,
      .platforms = kDesktop,
      .label_en = "Updates",
      .label_es = "Actualizaciones",
      .help_en = "Latest GitHub release status.",
      .help_es = "Estado de la última versión en GitHub."});
  out.push_back(Setting{
      .id = "gow2_update_check",
      .tab = Tab::kSystem,
      .kind = Kind::kToggle,
      .platforms = kDesktop,
      .label_en = "Check for updates",
      .label_es = "Buscar actualizaciones",
      .help_en = "Checks GitHub at most twice a day. Sends no other data.",
      .help_es = "Consulta GitHub como máximo dos veces al día. No envía otros datos."});
  out.push_back(Setting{
      .id = "update_download",
      .tab = Tab::kSystem,
      .kind = Kind::kAction,
      .platforms = kDesktop,
      .label_en = "Download",
      .label_es = "Descargar",
      .help_en = "Opens the latest release page in your browser. In fullscreen the game minimizes so you can see it.",
      .help_es = "Abre la página de la última versión en el navegador. En pantalla completa el juego se minimiza para que la veas."});
  out.push_back(Setting{
      .id = "update_install",
      .tab = Tab::kSystem,
      .kind = Kind::kAction,
      .platforms = kDesktop,
      .label_en = "Update and restart",
      .label_es = "Actualizar y reiniciar",
      .help_en = "Downloads the new version, checks it and replaces the game files in this folder, then restarts. Your settings, saves, mods and game data stay.",
      .help_es = "Descarga la versión nueva, la verifica y reemplaza los archivos del juego en esta carpeta, y reinicia. Tus ajustes, partidas, mods y datos del juego se quedan."});
  out.push_back(Setting{
      .id = "gow2_update_auto_install",
      .tab = Tab::kSystem,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kDesktop,
      .label_en = "Install updates automatically",
      .label_es = "Instalar actualizaciones automáticamente",
      .help_en = "Downloads new versions in the background and installs them the next time the game starts.",
      .help_es = "Descarga las versiones nuevas en segundo plano y las instala la próxima vez que abras el juego."});
  out.push_back(Setting{
      .id = "update_check_now",
      .tab = Tab::kSystem,
      .kind = Kind::kAction,
      .platforms = kDesktop,
      .label_en = "Check now",
      .label_es = "Buscar ahora",
      .help_en = "Checks GitHub now when update checks are enabled.",
      .help_es = "Consulta GitHub ahora si la búsqueda de actualizaciones está activada."});
  out.push_back(Setting{
      .id = "update_dismiss",
      .tab = Tab::kSystem,
      .kind = Kind::kAction,
      .platforms = kDesktop,
      .label_en = "Skip this version",
      .label_es = "Omitir esta versión",
      .help_en = "Hides the notice for this release; a newer release will show again.",
      .help_es = "Oculta el aviso de esta versión; una versión posterior volverá a avisar."});
  out.push_back(Setting{
      .id = "gow2_menu_language",
      .tab = Tab::kSystem,
      .kind = Kind::kChoice,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Menu language",
      .label_es = "Idioma del menú",
      .help_en = "Language of this menu.",
      .help_es = "Idioma de este menú.",
      .choices = {
          C("auto", "Automatic", "Automático"),
          C("en", "English"),
          C("es", "Español"),
      }});
  out.push_back(Setting{
      .id = "user_language",
      .tab = Tab::kSystem,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Subtitles and text",
      .label_es = "Subtítulos y textos",
      .help_en = "Language of the game's menus, text and subtitles. Every language here is on the retail disc. Applies after a restart.",
      .help_es =
          "Idioma de los menús, textos y subtítulos del juego. Todos los idiomas de la lista vienen en el disco original. Se aplica al reiniciar.",
      .choices = {
          C("1", "English"),
          C("5", "Español (Latinoamérica)"),
          C("4", "Français"),
          C("3", "Deutsch"),
          C("6", "Italiano"),
          C("11", "Polski"),
          C("12", "Russian", "Ruso"),
          C("7", "Korean", "Coreano"),
          C("8", "Traditional Chinese", "Chino tradicional"),
      }});
  out.push_back(Setting{
      .id = "gow2_voice_language",
      .tab = Tab::kSystem,
      .kind = Kind::kChoice,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Voices",
      .label_es = "Voces",
      .help_en = "Language of the voices. The retail disc has English, Latin American Spanish and French voices; \"Same as subtitles\" uses the subtitle language's voices when the disc has them, English otherwise. Applies after a restart.",
      .help_es =
          "Idioma de las voces. El disco original trae voces en inglés, español latino y francés; «Igual que los subtítulos» usa las voces del idioma de los subtítulos si el disco las trae, si no, inglés. Se aplica al reiniciar.",
      .choices = {
          C("auto", "Same as subtitles", "Igual que los subtítulos"),
          C("en", "English"),
          C("es", "Español (Latinoamérica)"),
          C("fr", "Français"),
      }});
  out.push_back(Setting{
      .id = "gow2_skip_intro_movies",
      .tab = Tab::kSystem,
      .kind = Kind::kToggle,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Skip intro videos",
      .label_es = "Saltar videos de inicio",
      .help_en = "Skips the Epic Games and Microsoft Game Studios logos at start. The game's own cinematics still play.",
      .help_es = "Salta los logos de Epic Games y Microsoft Game Studios al arrancar. Las cinemáticas del juego se siguen viendo."});
  out.push_back(Setting{
      .id = "gow2_post_load_pause",
      .tab = Tab::kSystem,
      .kind = Kind::kNumber,
      .apply = Apply::kRestart,
      .platforms = kAllPlatforms,
      .label_en = "Loading screen hold",
      .label_es = "Espera tras la carga",
      .help_en =
          "Seconds the loading screen stays after a level has loaded. The original game waits 4, "
          "the port 1; less gets you playing sooner, but textures may still sharpen for a moment.",
      .help_es =
          "Segundos que la pantalla de carga sigue después de cargar el nivel. El juego original "
          "espera 4, el port 1; con menos juegas antes, pero las texturas pueden tardar un momento "
          "en verse nítidas.",
      .min = 0.0,
      .max = 4.0,
      .step = 0.5,
      .decimals = 1,
      .unit = "s"});
  out.push_back(Setting{
      .id = "gow2_skip_hint",
      .tab = Tab::kSystem,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kDesktop,
      .label_en = "Show how to skip cinematics",
      .label_es = "Mostrar cómo saltar cinemáticas",
      .help_en = "While a cinematic plays, a corner note shows the button that skips it (Back on a controller, Tab on the keyboard). Only the host can skip.",
      .help_es = "Mientras se ve una cinemática, una nota en la esquina muestra el botón que la salta (Back en el mando, Tab en el teclado). Solo el anfitrión puede saltarla."});
  out.push_back(Setting{
      .id = "gow2_launcher",
      .tab = Tab::kSystem,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "Show options at start",
      .label_es = "Mostrar opciones al iniciar",
      .help_en = "Opens these options before the game loads, with a Play button. Changes that need a restart "
                 "apply when you press Play.",
      .help_es = "Abre estas opciones antes de cargar el juego, con un botón Jugar. Los cambios que requieren "
                 "reinicio se aplican al pulsar Jugar."});
  out.push_back(Setting{
      .id = "gow2_menu_advanced",
      .tab = Tab::kSystem,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Show advanced options",
      .label_es = "Mostrar opciones avanzadas",
      .help_en = "Shows diagnostic and expert rows.",
      .help_es = "Muestra filas de diagnóstico y para expertos."});
  out.push_back(Setting{
      .id = "present_screenshot_key_enabled",
      .tab = Tab::kSystem,
      .kind = Kind::kToggle,
      .apply = Apply::kNow,
      .platforms = kWindows,
      .label_en = "F12 screenshots",
      .label_es = "Capturas con F12",
      .help_en =
          "F12 saves the game picture, without menus, as a PNG in Pictures\\Gears of War 2 PC. "
          "Direct3D 12 only.",
      .help_es =
          "F12 guarda la imagen del juego, sin menús, como PNG en Imágenes\\Gears of War 2 PC. "
          "Solo Direct3D 12."});
  out.push_back(Setting{
      .id = "runtime_settings",
      .tab = Tab::kSystem,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .need = Need::kGameRunning,
      .label_en = "All runtime settings",
      .label_es = "Todos los ajustes del runtime",
      .help_en = "The runtime's own settings list (F4).",
      .help_es = "La lista de ajustes del propio runtime (F4)."});
  out.push_back(Setting{
      .id = "restart_game",
      .tab = Tab::kSystem,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kDesktop,
      .label_en = "Restart the game",
      .label_es = "Reiniciar el juego",
      .help_en = "Saves nothing by itself: save first. Restarts with the same options.",
      .help_es = "No guarda nada por sí solo: guarda antes. Reinicia con las mismas opciones."});
  out.push_back(Setting{
      .id = "quit_game",
      .tab = Tab::kSystem,
      .kind = Kind::kAction,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Quit the game",
      .label_es = "Salir del juego",
      .help_en = "Closes the game; open it again to apply restart options.",
      .help_es = "Cierra el juego; ábrelo de nuevo para aplicar las opciones que piden reinicio."});
  out.push_back(Setting{
      .id = "config_path",
      .tab = Tab::kSystem,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Settings file",
      .label_es = "Archivo de ajustes",
      .help_en = "Where this menu saves.",
      .help_es = "Dónde guarda este menú."});
  out.push_back(Setting{
      .id = "version",
      .tab = Tab::kSystem,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Version",
      .label_es = "Versión",
      .help_en = "This build of the port.",
      .help_es = "Esta versión del port."});
  out.push_back(Setting{
      .id = "menu_shortcut",
      .tab = Tab::kSystem,
      .kind = Kind::kInfo,
      .apply = Apply::kNow,
      .platforms = kAllPlatforms,
      .label_en = "Open this menu",
      .label_es = "Abrir este menú",
#if defined(__ANDROID__)
      .help_en = "Gear, or Back + Start on a controller, or Options > Device Options in the game.",
      .help_es = "Engranaje, o Back + Start en el mando, u Opciones > Opciones del dispositivo en el juego."});
#else
      .help_en = "F10, or Back + Start on a controller, or Options > PC Options in the game.",
      .help_es = "F10, o Back + Start en el mando, u Opciones > Opciones de PC en el juego."});
#endif
}

std::vector<Setting> BuildCatalog() {
  std::vector<Setting> out;
  AddDisplay(out);
  AddGraphicsUpscaling(out);
  AddGraphicsPatches(out);
  AddGraphicsQuality(out);
  AddControls(out);
  AddKeybinds(out);
  AddPadButtons(out);
  AddTouch(out);
  AddMultiplayer(out);
  AddHost(out);
  AddTexturePackBuilder(out);
  AddSaves(out);
  AddAudio(out);
  AddSystem(out);
  return out;
}

}  // namespace

const std::vector<Setting>& Catalog() {
  static const std::vector<Setting> catalog = BuildCatalog();
  return catalog;
}

const Setting* FindSetting(std::string_view id) {
  for (const Setting& s : Catalog()) {
    if (s.id == id) return &s;
  }
  return nullptr;
}

std::string_view Text(TextId id, Lang lang) {
  switch (id) {
    case TextId::kTitle:
#if defined(__ANDROID__)
      return Pick("DEVICE OPTIONS", "OPCIONES DEL DISPOSITIVO", lang);
#else
      return Pick("PC OPTIONS", "OPCIONES DE PC", lang);
#endif
    case TextId::kTabDisplay:
      return Pick("Display", "Pantalla", lang);
    case TextId::kTabGraphics:
      return Pick("Graphics", "Gráficos", lang);
    case TextId::kTabControls:
      return Pick("Controls", "Controles", lang);
    case TextId::kTabTouch:
      return Pick("Touch", "Táctil", lang);
    case TextId::kTabMultiplayer:
      return Pick("Multiplayer", "Multijugador", lang);
    case TextId::kTabSaves:
      return Pick("Saves", "Partidas", lang);
    case TextId::kTabAudio:
      return Pick("Audio", "Audio", lang);
    case TextId::kTabSystem:
      return Pick("System", "Sistema", lang);
    case TextId::kPageKeybinds:
      return Pick("Key bindings", "Asignación de teclas", lang);
    case TextId::kPagePadButtons:
      return Pick("Controller buttons", "Botones del mando", lang);
    case TextId::kPageHost:
      return Pick("Host over the internet", "Alojar por internet", lang);
    case TextId::kPageTexturePackBuilder:
      return Pick("Build texture pack", "Crear pack de texturas", lang);
    case TextId::kOn:
      return Pick("On", "Sí", lang);
    case TextId::kOff:
      return Pick("Off", "No", lang);
    case TextId::kApplyNow:
      return Pick("Now", "Al instante", lang);
    case TextId::kApplyNextLevel:
      return Pick("Next level", "Próximo nivel", lang);
    case TextId::kApplyRestart:
      return Pick("Restart", "Al reiniciar", lang);
    case TextId::kRestartBanner:
      return Pick("Restart the game to apply: ", "Reinicia el juego para aplicar: ", lang);
    case TextId::kUnsavedTitle:
      return Pick("Save your changes?", "¿Guardar los cambios?", lang);
    case TextId::kUnsavedSave:
      return Pick("Save", "Guardar", lang);
    case TextId::kUnsavedDiscard:
      return Pick("Discard", "Descartar", lang);
    case TextId::kUnsavedCancel:
      return Pick("Cancel", "Cancelar", lang);
    case TextId::kSaved:
      return Pick("Saved to", "Guardado en", lang);
    case TextId::kSaveFailed:
      return Pick("Could not save", "No se pudo guardar", lang);
    case TextId::kPressAKey:
      return Pick("Press a key (Esc cancels)", "Pulsa una tecla (Esc cancela)", lang);
    case TextId::kHintChange:
      return Pick("Change", "Cambiar", lang);
    case TextId::kHintBack:
      return Pick("Back", "Atrás", lang);
    case TextId::kHintDefault:
      return Pick("Default", "Predeterminado", lang);
    case TextId::kHintSave:
      return Pick("Save", "Guardar", lang);
    case TextId::kHintTabs:
      return Pick("Tabs", "Pestañas", lang);
    case TextId::kHintClose:
      return Pick("Close", "Cerrar", lang);
    case TextId::kHintQuit:
      return Pick("Quit game", "Salir del juego", lang);
    case TextId::kHintMove:
      return Pick("Move", "Mover", lang);
    case TextId::kQuitTitle:
      return Pick("Quit the game?", "¿Salir del juego?", lang);
    case TextId::kQuitConfirm:
      return Pick("Quit", "Salir", lang);
    case TextId::kQuitCancel:
      return Pick("Cancel", "Cancelar", lang);
    case TextId::kQuitSavesNote:
      return Pick("Your changes are saved first.", "Tus cambios se guardan antes de salir.", lang);
    case TextId::kOpeningDownload:
      return Pick("Opening the download page in your browser: ",
                  "Abriendo la página de descarga en el navegador: ", lang);
    case TextId::kCineSkip:
      return Pick("Skip cinematic", "Saltar cinemática", lang);
    case TextId::kCineHostOnly:
      return Pick("Only the host can skip the cinematic", "Solo el anfitrión puede saltar la cinemática", lang);
    case TextId::kHintPlay:
      return Pick("Play", "Jugar", lang);
    case TextId::kEditTextTitle:
      return Pick("Edit", "Editar", lang);
    case TextId::kEditTextOk:
      return Pick("OK", "Aceptar", lang);
    case TextId::kEditTextCancel:
      return Pick("Cancel", "Cancelar", lang);
  }
  return {};
}

std::string_view Label(const Setting& s, Lang lang) { return Pick(s.label_en, s.label_es, lang); }

std::string_view Help(const Setting& s, Lang lang) { return Pick(s.help_en, s.help_es, lang); }

std::string_view DisabledHelp(const Setting& s, Lang lang) {
  return Pick(s.disabled_help_en, s.disabled_help_es, lang);
}

std::string_view ChoiceLabel(const Choice& c, Lang lang) {
  return Pick(c.label_en, c.label_es, lang);
}

std::string_view TabName(Tab tab, Lang lang) {
  switch (tab) {
    case Tab::kDisplay:
      return Text(TextId::kTabDisplay, lang);
    case Tab::kGraphics:
      return Text(TextId::kTabGraphics, lang);
    case Tab::kControls:
      return Text(TextId::kTabControls, lang);
    case Tab::kTouch:
      return Text(TextId::kTabTouch, lang);
    case Tab::kMultiplayer:
      return Text(TextId::kTabMultiplayer, lang);
    case Tab::kSaves:
      return Text(TextId::kTabSaves, lang);
    case Tab::kAudio:
      return Text(TextId::kTabAudio, lang);
    case Tab::kSystem:
      return Text(TextId::kTabSystem, lang);
  }
  return {};
}

}  // namespace rex::glue::options
