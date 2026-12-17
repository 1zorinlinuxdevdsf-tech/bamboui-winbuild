---
title: "Referencia de manifiestos"
group: reference
order: 30
summary: "Cada campo de component.json y de un clip de animación: qué valida el build, qué lee el parser y qué pasa cuando algo está mal."
---

# Referencia de manifiestos

Hay dos manifiestos en BamboUI y ambos son datos, no código:
`components/<id>/data/component.json` (identidad y props de un
componente) y `animations/<scope>/<name>.json` (un clip). Esta página es
su esquema completo; el contrato de carpetas está en
[Crear un componente](../components/creating-a-component.md).

## component.json

| Campo | Tipo | Requerido | Qué valida / lee el sistema |
| --- | --- | --- | --- |
| `id` | string | Sí | Debe casar con el nombre de la carpeta y con el patrón minúscula_guion_bajo (letra inicial seguida de [a-z0-9_]). Sin id válido, parse_manifest devuelve vacío y CMake aborta la configuración con la ruta del fichero. |
| `name` | string | No | Nombre legible para logs. Default: el id. |
| `version` | string | No | Versión del manifiesto. Default: 0.0.0. Informativo para el registro. |
| `entry` | string | No | Sufijo del símbolo C del entry point. Debe coincidir con el id (el símbolo deriva de él). Default: el id. |
| `description` | string | No | Informativo. Es la frase que las páginas de componentes de esta doc reproducen. |
| `props` | objeto | Sí en la práctica | Esquema de props: clave → especificación (abajo). |
| `animations` | objeto | No | Mapa rol → id de clip (p. ej. state → switch/state/thumb). El registro lo expone por animation(id, rol). |

Cada entrada de `props`:

| Campo | Valores | Significado |
| --- | --- | --- |
| `type` | string, number, boolean | Tipo del valor en la bolsa `Props`. |
| `default` | del tipo declarado | Valor que el registro aplica cuando el llamante no pasa la clave. |
| `required` | boolean | Si falta y no hay default, el registro avisa al crear. |

Comportamientos verificados en el sistema:

- **Defaults + override**: el registro rellena los defaults del manifiesto y
  luego superpone las props del llamante (merge gana el llamante). El core
  nunca interpreta el significado de una clave.
- **Recarga en caliente**: con la ventana abierta, editar defaults o bindings
  de animación se aplica en el siguiente build sin recompilar (el vigilante
  de manifiestos conserva el último manifiesto bueno ante una edición rota o
  un id que ya no casa con su carpeta). Añadir o quitar un componente sí
  pide rebuild: la identidad no es dato.
- **Validación en CMake**: carpeta sin alguna de data/api/syntax/logic/ui,
  id distinto del nombre de carpeta o formato inválido abortan la
  configuración señalando el componente.

## Clips de animación

| Campo | Tipo | Significado |
| --- | --- | --- |
| `schema` | number | Versión del formato del clip. Requerido: sin schema la configuración falla señalando la ruta. |
| `id` | string | scope/role/name (p. ej. switch/state/thumb). Requerido y único en todo el árbol de clips: un id duplicado aborta la configuración. |
| `scope` | string | Dueño del clip: global o el id del componente. Debe coincidir con el prefijo del id. |
| `target` | string | Quién puede reproducirlo: asterisco para cualquiera, o el id de un solo componente. |
| `role` | string | state, feedback, enter, exit, transition o loop (vocabulario del sistema). |
| `description` | string | Nota para editores. |
| `tick_rate` | number | Frames por segundo en la tabla almacenada (los clips del árbol usan 120). |
| `duration_ms` | number | Duración explícita opcional. Positiva: reescala la línea temporal conservando forma y easings, también en clips densos. |
| `loop` | boolean | Capacidad de repetir. Nunca repite solo: quien reproduce debe pedirlo también. |
| `paint_hz` | number | Opcional, default 0. Cadencia de muestreo (Hz) para clips paint-only en loop (`Element::motion`); 0 = cada frame, p. ej. 30 para fondos. Debe ser >= 0. |
| `channels` | objeto | Forma densa horneada: canal → { frames: [...] } uniformemente espaciados y ya eased. |
| `keys` | array | Forma autoral dispersa: at (ms) → values por canal, con ease opcional por key. Se hornea a frames al cargar. |

Easings conocidos (único vocabulario cerrado en código, junto a los canales):
in_cubic, out_cubic, in_out_cubic, out_quint, in_out_sine, out_back (cualquier otro nombre, incluido `linear`, cae a la identidad). El canal
`t` es la curva que todo componente consume como progreso.

Sin `duration_ms`, la duración de un clip denso se deriva como
(frames menos 1) dividido por tick_rate, y la de uno de keys es la última key.

## Siguientes pasos

- [Crear un componente](../components/creating-a-component.md) — el contrato de carpeta.
- [Animaciones](../guides/animations.md) — cómo se reproducen.
