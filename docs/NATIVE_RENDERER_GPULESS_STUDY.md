# Native renderer sin command processor: estudio del modo GPU-less de UE3 en Gears 2

Estudio de solo identificación (2026-12-15), a partir de la implementación de
[squarehole360](https://github.com/GloriousEggroll/squarehole360) para Gears of War 3
(`docs/direct-renderer-plan.md` de ese repo: su Stage 1 «no command processor» ya funciona y es
el default de su renderer nativo) y del layout del device que este repo ya conoce
([NATIVE_RENDERER_DEVICE_LAYOUT.md](NATIVE_RENDERER_DEVICE_LAYOUT.md)). Nada de esto está
implementado todavía en Gears 2; es el mapa para hacerlo sin redescubrir.

## La idea (Stage 1 de squarehole360)

El runtime Direct3D del XDK tiene un modo para correr sin GPU, pensado para detectar cuelgues:
cuando está activo, el submit no escribe ni el ring buffer ni `CP_RB_WPTR`, y el emisor de
marcas de fence completa el serial directamente en el bloque de completado del device. Squarehole
activa ese modo una vez creado el device y ejecuta los draws capturados de las llamadas Direct3D
directamente en el hilo del command processor (que queda ocioso sin paquetes), publicando los
resultados de occlusion queries en cuanto se planifican. Resultado medido por ellos en Gears 3:
sin decodificar PM4, sin emparejar paquetes, sin la latencia de ida y vuelta de las queries.

## El flag en Gears 2

En la misma vecindad del struct del device que en Gears 3 (allí `device+0x2B3D` bit `0x02`),
pero el byte `device+10940` (`device+0x2ABC`) es un byte de flags del device con varios bits:
26 funciones lo leen y 7 lo escriben en el código generado. Mapa de bits leídos (2026-12-15,
búsqueda en `generated/default/*.cpp`):

| Bit | Lectores que gatean con él |
|---|---|
| `0x80` | `sub_8298C1A0` (submit: salta pedir ring `sub_8298BC58`, abrir ventana `sub_8298B5B0` y kickoff `sub_8298C0C8`; y salta la espera `sub_8298C2A0`), `sub_8298BF40`, `sub_82989A10` |
| `0x01` | `sub_82980210` y `sub_82980B20` (DrawIndexed: con el bit puesto salta la escritura del paquete `DRAW_INDX` al ring) |
| `0x02`, `0x08`, `0x10`, `0x20`, `0x40` | estados y dibujos varios (`82989438`, `8297CA20`, `8297F570`, `82978120`, `82981ED8`, `8298DE88`, `8298F600`…) |

Escritores: `sub_82803F38`, `sub_8297F570`/`sub_8297F8B8` (insertan el bit `0x01` desde un
argumento: probablemente un set-state del runtime), `sub_82988F50`, `sub_829890C0`,
`sub_82989438`, `sub_82990418`. El byte vecino 10941 bit `0x02` se pone en `sub_8298C1A0` tras
esperar el submit normal, y su bit `0x20` gatea caminos en `sub_8298BF40`.

Todavía no está aislado si el modo sin GPU de Gears 2 es un solo bit (candidato: `0x80`, que ya
cubre submit y espera) o si el camino de cuelgue pone `0x80` y `0x01` a la vez (red de seguridad
de dibujos). Antes de activar nada hay que encontrar quién pone el `0x80` en el runtime (la
detección de cuelgue) y completar: el emisor de marcas de fence (en Gears 3 completa el serial
en `device+0x2B10` sin PIX hook) y el camino de Present/swap.

## Qué hay que construir del lado host

1. **Activación**: poner los bits candidatos del byte 10940 del device una vez creado (punto: el
   hook de creación de device que el frontend ya usa; ver DEVICE_LAYOUT). Detrás de un cvar nuevo,
   reinicio requerido, nunca default al principio.
2. **Ejecutor directo**: hoy el frontend nativo reescribe el `DRAW_INDX` *en el ring* y el
   command processor lo encuentra como paquete `NATV`. Sin ring no hay paquetes: el hook tiene
   que entregar el snapshot a una cola que el hilo del CP drene en orden de API (el
   `PostDirectWork` de squarehole), incluyendo clears y los paquetes de estado que hoy viajan en
   el ring. Las arenas rotan cada 4 frames; sin paquetes el drenaje marca el ritmo.
3. **Queries**: la obtención de resultados (`GetData` sobre el device) tiene que esperar al
   resultado real publicado por el ejecutor, no al serial de fence (que ahora se completa en
   CPU al instante).
4. **Present**: `VdSwap`/Present tiene ramas «sin GPU» en Gears 3; hay que encontrar la de
   Gears 2 y sustituir el swap PM4 por el directo.
5. **Memexport**: las copias GPU→guest siguen escribiendo memoria del invitado al ejecutarse en
   el punto de API; con `readback_memexport=false` el modo de referencia de squarehole no lee
   antes de tiempo. Verificar el default de este puerto antes de asumirlo.
6. **Backpressure**: con las fences completando en CPU, lo único que frena al hilo del juego es
   el límite de frames en vuelo del presentador; hay que conservar ese freno o el juego corre
   por delante del host.

## Riesgos y verificación

- El bit puede tener lectores fuera del submit (creación de recursos, reset del device) que
  asuman GPU presente; el estudio previo es una búsqueda exhaustiva de `device+10940` en el
  código generado.
- Sin paquetes desaparecen las defensas actuales por fallos parciales: un draw mal capturado ya
  no cae al camino PM4 (hoy el frontend conserva el paquete original cuando no califica).
- Verificación por fases como en el resto del puerto: primero solo el menú principal y la
  pantalla de título (sin draws de escena), comparando contra el camino actual frame a frame;
  después una escena pesada y una cinemática; al final el barrido de capítulos
  (`scripts/chapter-sweep.ps1`).
- Ganancia esperada si sale bien: desaparece el coste por draw del command processor en PC
  (hoy el techo en escenas de muchos draws, PERFORMANCE §3.1) y la latencia de queries; en
  Android el beneficio es menor mientras el coste sea de GPU por pase, pero el drenaje en orden
  de API permite fusionar trabajo que hoy el PM4 separa.

## Estado

Identificación y primer spike (2026-12-15), detrás del cvar de prueba
`gow2_gpu_less_spike_mask` en el frontend nativo (OR una vez en el byte 10940 tras el primer
draw capturado; 0 = apagado):

- Máscara `0x80` en el arranque: el juego llega hasta aplicar los script patches y se queda
  ahí (sin FRAMESTATS nuevos; el proceso sigue vivo con el guard de input haciendo poll).
- Máscara `0x80` ya en el nivel (capítulo 2 cargado y estable a ~75 fps): FRAMESTATS cada 5 s
  hasta el spike, y ninguno después; la captura tras el spike tampoco llega. El hilo del juego
  se bloquea en la siguiente espera.
- Máscara `0x81` en el nivel: el mismo bloqueo.

Lectura: el bit `0x80` sí es el gate del submit (sin él no hay FRAMESTATS nuevos porque el
hilo que espera la fence no vuelve), pero la compleción de fences en CPU del modo sin GPU
gatea en otro sitio que no son los bits `0x01`/`0x80` del byte 10940 - candidatos a leer en el
emisor de fences: los bits del byte 10941, el global que `sub_8298C1A0` prueba
(`0x82CD4BC4`) y el campo `device+13232` que también salta el submit. Siguiente paso:
identificar el emisor de marcas de fence de Gears 2 (el que escribe el paquete de evento y
guarda el serial) y su condición de compleción inmediata, antes de cablear drenaje alguno.

Nota de la sesión (2026-12-15): `sub_8298BF40`, llamado siempre desde el submit, es un
emisor de paquetes PM4 al ring (escribe headers `0x81xxxxxx` y carga útil en los buffers de
`device+13368`/`device+13536`) con dos caminos según el bit `0x80` del byte 10940 y el bit
`0x20` del 10941. No es el emisor de fences de eventos (eso sigue sin identificar;
candidatos no leídos: `sub_8298E2E0` y `sub_8298DE88`, este último lector de los bits
`0x10`/`0x40` del mismo byte).

Iteración 2 del spike (misma sesión): con el hook del frontend sobre `sub_8298C2A0`
(la espera) devolviendo al instante con el spike activo, el bloqueo persiste igual, y el
hook confirma que `sub_8298C2A0` **nunca se llama** tras aplicar la máscara (el propio
`sub_8298C1A0` la salta con el bit `0x80`). El hilo del juego se bloquea en otra espera:
lo probable es el bucle de espacio de ring en los emisores de paquetes o el poll de
compleción de fence en Present, ambos inline en el código del runtime. Tampoco hay ningún
escritor del bit `0x80` en el código del juego (búsqueda de stores a `+10940` con
`128|0x80` cerca: ninguno): en Gears 3 el host pone el flag igual que este spike. Siguiente
paso: identificar con Ghidra el emisor de fences y el camino de Present de esta build
concreta, o muestrear dónde se bloquea el hilo con un volcado de pila en vivo.

## El emisor de fences, identificado (2026-12-15, iteraciones 3-5)

Muestreando la pila del hilo bloqueado (watchdog del spike + tabla de mapeo RIP→función),
el hilo está dentro de `sub_8298B2C8`: la espera de fence que llama `sub_8298B380` (su único
llamante) en dos sitios. `B2C8` sondea el contador de compleción `*(device+10896)+4`
contra el serial objetivo con esperas temporizadas (`sub_82977688`); el emisor es `B380`,
que inserta el serial en `device+14916/14924` y espera cruzando por `B2C8`. Con el bit
`0x80` puesto, `sub_8298C1A0` salta el submit y la espera `C2A0`, pero `B380` sigue
esperando en `B2C8` porque nadie ejecuta el paquete de fence que mueve el contador.

**Puente de fences**: enganchar `B2C8` para que, con el modo directo activo, drene la cola
directa (SDK 0120) y vuelva al instante es el contrato completo del lado guest: el juego se
cree la fence porque los draws encolados ya se emitieron en orden. Engancharlo al principio
(boot) rompía las esperas síncronas de carga (el guest reutilizaba recursos con el CP aún
leyendo el anillo); la forma que funciona es aplicar la puerta del lado CP solo tras un
toggle en runtime ya en gameplay (el cvar `gow2_direct_draws` con transición off→on tras
300 ticks), dejando que el anillo siga llevando resolves/estados/interrupciones/swap.

**Estado medido**: con la puerta aplicada en gameplay (capítulo 2), la escena se renderiza
correcta por la cola directa (capturas antes/después animadas y coherentes), pero el
híbrido anillo+cola rinde muy por debajo del camino por paquetes (~1.5 fps tras minutos de
presión de cola en la última prueba: el coste de aplicar snapshots + ejecutar el resto del
anillo satura el hilo del CP). El ejecutor directo completo estilo squarehole (sin anillo,
capturando también resolves e interrupciones en orden de API) es el paso que falta para
que esto sea una ruta recomendable; hoy queda tras el cvar experimental, apagado por
defecto, con esta evidencia en vez de una afirmación.
