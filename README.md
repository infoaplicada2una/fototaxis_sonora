# Fototaxis sonora

**Candela Di Genova** Informática Aplicada 2 (UNA).

Instalación interactiva audiovisual: una proyección oscura habitada por polillas que buscan la luz, y un paisaje sonoro que nace de ellas. La persona frente a la Kinect abre las manos y enciende dos lámparas; cada lámpara es una nota, y las polillas que orbitan a su alrededor son los armónicos de esa nota.

## Concepto

La fototaxis es el movimiento de un animal hacia (o lejos de) la luz. Las polillas no eligen la lámpara: son atraídas. La obra pone a la persona en el lugar de la luz. Mientras nadie está frente al sensor, la pantalla queda en reposo, con un poema y una instrucción; al abrir las manos aparecen lámparas, y con ellas las polillas, el sonido y el paisaje.

Cada polilla es a la vez un cuerpo físico y una voz sonora. Alrededor de una lámpara, mediante síntesis aditiva el conjunto de polillas forma el espectro de una nota: la lámpara es la fundamental y cada polilla un armónico (n × fundamental). Con una lámpara oyen una nota; con dos, un acorde, y con el movimiento de las manos el timbre y la posición de las voces cambian. El cuerpo de la persona (silueta) es un obstáculo y un refugio: si se queda quieta, las polillas se posan sobre ella; si se agita, se alteran.

Cada 60 segundos aparece un depredador (un búho o dos sapos) durante 30 segundos. Las polillas se alejan de él y la luz lo repele, de modo que la persona puede proteger al enjambre sosteniendo las lámparas.

## Cómo funciona

```
cuerpo → Kinect → Python (MediaPipe) → openFrameworks (Box2D) → Plugdata → parlantes
                                              ↓
                                         proyector
```

**Captura.** Una Kinect v1 entrega imagen infrarroja y mapa de profundidad (ofxKinect / libfreenect). El IR se envía a un proceso de Python por TCP (puerto 9100).

**Seguimiento (`bin/data/tracker`).** `tracker.py` usa MediaPipe Hands para detectar las manos y devuelve por OSC (puerto 3333) la posición y la apertura de cada una. Opcionalmente, MediaPipe Selfie Segmenter produce la silueta de la persona (`silhouette.py` convierte la máscara en contornos).

**Física y visual (`src`).** openFrameworks 0.12.1 con ofxBox2d. Las polillas son cuerpos circulares que orbitan la lámpara más cercana; la silueta es un borde estático de Box2D, que se obtiene recortando la profundidad de la Kinect entre 600 y 2600 mm; con la tecla `S` se alterna a la silueta de MediaPipe. La distancia de la mano (mm) modula la lámpara. El estado de la obra (reposo/obra), los depredadores y el paisaje de fondo viven en `ofApp`, `Depredador`, `Buho`, `Sapo` y `Paisaje`.

**Sonido (`sonido`).** openFrameworks envía por OSC (puerto 9000) a Plugdata: `/polilla`, `/lampara`, `/parcial`, `/buho` y `/sapo`. Los mensajes se reciben en `Sound.pd` (`netreceive -u -b 9000` → `oscparse` → `route`):

- **Lámpara:** la nota fundamental sale de la posición horizontal de la lámpara (escala pentatónica do–re–mi–sol–la, cinco zonas, tres octavas, con glissando e histéresis de 12 %).
- **Parciales:** cada polilla suena como un armónico n × fundamental, con amplitud 0.4/√n y solo armónicos consonantes. Según el registro, `especie.pd` elige un molde de insecto (grillo, ranita, campanita, saltamontes, zumbido, sapito) con su ritmo, pausas, brillo y vibrato propios.
- **Aleteo:** `polilla.pd` genera ruido filtrado distinto para polillas grandes y pequeñas.
- **Espacio:** el paneo estéreo de potencia constante se calcula en C++; todas las voces comparten una reverberación (`espacio.pd`) cuyo nivel respira lentamente.
- **Fondo y depredadores:** los grillos de fondo y las voces del búho (tres ululatos descendentes) y del sapo (dos croares) se sintetizan en Pd.

## Cómo ejecutarlo

Requisitos: Windows, Kinect v1 con driver libfreenect (instalado con Zadig), Visual Studio con openFrameworks 0.12.1, Python 3.10 y Plugdata.

1. **Addons de openFrameworks:** listados en `addons.make`. Crear un proyecto con el Project Generator en `apps/myApps/` y copiar `src/`, `bin/` y `addons.make` de esta carpeta.
2. **Tracker de Python:** ejecutar `bin/data/tracker/setup_tracker.bat`, que crea el entorno virtual e instala `requirements.txt`.
3. **Plugdata:** abrir `sonido/Sound.pd` y activar el DSP, calibrar volúmenes de OUT segun sala y parlantes. Los demás `.pd` deben quedar en la misma carpeta.
4. Compilar y ejecutar el proyecto de openFrameworks con la Kinect conectada. El tracker se inicia desde la propia aplicación.

## Controles

| Tecla | Acción |
|---|---|
| `V` | vista de la cámara infrarroja (manos, distancias) |
| `B` | vista de profundidad |
| `T` | muestra u oculta los textos y números de esas vistas |
| `S` | alterna la fuente de la silueta (profundidad / MediaPipe) |
| `R` | reinicia el tracker |
| `F` | pantalla completa |
| ↑ / ↓ | inclinación de la Kinect para calibrar en sala |


## Créditos

- `silhouette.py`: conversión de máscara a contornos, adaptada del repositorio de la cátedra IA2 *computer-vision-interactive-openFrameworks*.
- MediaPipe (Google), openFrameworks, ofxBox2d, ofxKinect / libfreenect, Plugdata.
