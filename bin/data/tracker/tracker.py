import os
import socket
import struct
import sys
import threading
import time
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
LOG = os.path.join(HERE, "tracker_log.txt")

TCP_HOST, TCP_PORT = "127.0.0.1", 9100   # de donde vienen los cuadros IR (el sketch)
OSC_HOST, OSC_PORT = "127.0.0.1", 3333   # a donde vuelven los landmarks (el sketch)
MODEL_COMPLEXITY = 1                      # 0 = más rápido, 1 = más preciso
DETECTION_CONF = 0.3                      # más bajo = detecta manos más lejos / más chicas (con más falsos positivos)
TRACKING_CONF = 0.4
PREPROCESAR = True                        # realza el contraste de la imagen IR antes de buscar manos

# Rescate de manos perdidas: cuando MediaPipe pierde una mano (por ejemplo al cerrarla), se vuelve
# a buscar en un recorte alrededor de donde estaba. En el recorte la mano ocupa mucho más del
# cuadro que el detector analiza, así se la reconoce al reabrirla en el mismo lugar sin acercarla.
ROI_RESCUE = True
ROI_SIZES = (280, 200)                    # lados del recorte, en píxeles de la imagen IR (640x480). Se alternan cuadro a cuadro:
                                          # un puño es chico y a veces se reconoce mejor con un recorte más ajustado
ROI_DETECTION_CONF = 0.2                  # más permisivo que DETECTION_CONF: el recorte ya es el lugar donde estaba la mano
ANCHOR_SECS = 60.0                        # cuánto tiempo se sigue buscando donde se perdió la mano

# Silueta de la persona: MediaPipe Selfie Segmenter (modelo "landscape", incluido en el paquete mediapipe) devuelve la
# máscara de la persona y silhouette.py (OpenCV) la convierte en contornos para el sketch.
SILUETA = True                            # False = solo manos. Ademas, el sketch le avisa en cada cuadro si la necesita (tecla S): con la profundidad no segmenta
SILUETA_CADA = 3                          # segmenta 1 de cada tantos cuadros (3 = unas 10 veces por segundo): cuanto menos, mas le quita al seguimiento de manos
SILUETA_UMBRAL = 0.5                      # probabilidad mínima de "persona" para que un píxel cuente
SILUETA_MAX_PERSONAS = 3


def log(msg):
    try:
        with open(LOG, "a", encoding="utf-8") as f:
            f.write(time.strftime("%H:%M:%S ") + msg + "\n")
    except OSError:
        pass


open(LOG, "w").close()
log("iniciando")

try:
    import numpy as np
    import cv2
    import mediapipe as mp
    from pythonosc.udp_client import SimpleUDPClient
    from silhouette import mask_to_blobs
except Exception:
    log("ERROR al importar librerías:\n" + traceback.format_exc())
    sys.exit(1)


def recv_exact(sock, n):
    buf = bytearray(n)
    view = memoryview(buf)
    got = 0
    while got < n:
        r = sock.recv_into(view[got:], n - got)
        if r == 0:
            raise ConnectionError("conexión cerrada")
        got += r
    return buf


class FrameReceiver(threading.Thread):
    """Lee cuadros sin parar y se queda solo con el último,
    así MediaPipe nunca procesa imágenes viejas."""

    def __init__(self, sock):
        super().__init__(daemon=True)
        self.sock = sock
        self.cond = threading.Condition()
        self.frame = None
        self.segmentar = False  # el sketch pide la silueta de MediaPipe (se actualiza con cada cuadro)
        self.seq = 0
        self.alive = True

    def run(self):
        try:
            while True:
                w, h, segmentar = struct.unpack("<HHB", recv_exact(self.sock, 5))
                if not (0 < w <= 4096 and 0 < h <= 4096):
                    raise ConnectionError("cabecera inválida")
                data = recv_exact(self.sock, w * h)
                gray = np.frombuffer(data, dtype=np.uint8).reshape(h, w)
                with self.cond:
                    self.frame = gray
                    self.segmentar = bool(segmentar)
                    self.seq += 1
                    self.cond.notify_all()
        except (OSError, ConnectionError, struct.error) as e:
            log("conexión terminada: %s" % e)
        finally:
            with self.cond:
                self.alive = False
                self.cond.notify_all()

    def next_frame(self, last_seq):
        with self.cond:
            self.cond.wait_for(lambda: self.seq != last_seq or not self.alive)
            if not self.alive:
                return None, last_seq
            return self.frame, self.seq


def detect_roi(hands_roi, rgb, cx, cy, size):
    """Busca una mano en un recorte de lado 'size' centrado en (cx, cy), normalizado 0..1.
    Devuelve los 21 landmarks [(x, y), ...] ya en coordenadas de la imagen completa, o None."""
    h, w = rgb.shape[:2]
    sx = min(size, w)
    sy = min(size, h)
    x0 = int(min(max(cx * w - sx / 2, 0), w - sx))
    y0 = int(min(max(cy * h - sy / 2, 0), h - sy))
    crop = np.ascontiguousarray(rgb[y0:y0 + sy, x0:x0 + sx])
    res = hands_roi.process(crop)
    if not res.multi_hand_landmarks:
        return None
    return [((x0 + p.x * sx) / w, (y0 + p.y * sy) / h) for p in res.multi_hand_landmarks[0].landmark]


def silueta_osc(segmenter, rgb):
    """Segmenta a la persona y arma el mensaje para el sketch:
    [cantidad de contornos, y por cada uno: cantidad de puntos, x, y, x, y ...] con x, y de 0 a 1 en la imagen."""
    persona = segmenter.process(rgb).segmentation_mask >= SILUETA_UMBRAL
    blobs = mask_to_blobs(persona, max_blobs=SILUETA_MAX_PERSONAS)
    payload = [len(blobs)]
    for blob in blobs:
        payload.append(len(blob["contour"]))
        for p in blob["contour"]:
            payload.extend((p["x"], p["y"]))
    return payload


def main():
    osc = SimpleUDPClient(OSC_HOST, OSC_PORT)

    # Espera a que el sketch abra el puerto (hasta 60 segundos)
    sock = None
    deadline = time.time() + 60
    while sock is None and time.time() < deadline:
        try:
            sock = socket.create_connection((TCP_HOST, TCP_PORT), timeout=2)
        except OSError:
            time.sleep(0.5)
    if sock is None:
        log("no se pudo conectar con el sketch")
        return
    sock.settimeout(None)
    log("conectado con el sketch")

    # Empieza a leer cuadros YA, antes de cargar los modelos: si no, mientras MediaPipe carga
    # el buffer se llena y el sketch se queda trabado enviando (y la Kinect se desconecta).
    receiver = FrameReceiver(sock)
    receiver.start()

    hands = mp.solutions.hands.Hands(
        static_image_mode=False,
        max_num_hands=2,
        model_complexity=MODEL_COMPLEXITY,
        min_detection_confidence=DETECTION_CONF,
        min_tracking_confidence=TRACKING_CONF,
    )
    # segunda instancia, solo para el rescate: analiza cada recorte desde cero (sin seguimiento)
    hands_roi = mp.solutions.hands.Hands(
        static_image_mode=True,
        max_num_hands=1,
        model_complexity=MODEL_COMPLEXITY,
        min_detection_confidence=ROI_DETECTION_CONF,
    ) if ROI_RESCUE else None

    # model_selection=1: modelo landscape (144x256)
    segmenter = mp.solutions.selfie_segmentation.SelfieSegmentation(model_selection=1) if SILUETA else None

    clahe = cv2.createCLAHE(clipLimit=3.0, tileGridSize=(8, 8))

    last = 0
    cuadro = 0  # cuenta los cuadros, para alternar el tamaño del recorte
    anchors = []  # (x, y, t): última posición conocida de cada mano
    while True:
        gray, last = receiver.next_frame(last)
        if gray is None:
            break
        h, w = gray.shape
        cuadro += 1
        if PREPROCESAR:
            # La luz infrarroja se debilita con la distancia: se saca el granulado y se estira el contraste
            gray = cv2.GaussianBlur(gray, (3, 3), 0)
            gray = clahe.apply(gray)
        rgb = cv2.cvtColor(gray, cv2.COLOR_GRAY2RGB)

        result = hands.process(rgb)
        found = [[(p.x, p.y) for p in hand.landmark] for hand in (result.multi_hand_landmarks or [])]

        if hands_roi is not None:
            now = time.time()
            keep = []
            for ax, ay, at in anchors:
                if now - at > ANCHOR_SECS:
                    continue
                # si ya hay una mano detectada cerca de este punto, es la misma
                if any(abs(lm[9][0] - ax) < 0.12 and abs(lm[9][1] - ay) < 0.16 for lm in found):
                    continue
                if len(found) < 2:
                    lm = detect_roi(hands_roi, rgb, ax, ay, ROI_SIZES[cuadro % len(ROI_SIZES)])
                    if lm is not None:
                        found.append(lm)
                        continue
                keep.append((ax, ay, at))
            # se recuerdan las manos perdidas que todavía se buscan y las que se ven ahora
            anchors = (keep + [(lm[9][0], lm[9][1], now) for lm in found])[-2:]

        # Formato del mensaje: [ancho, alto, n_manos, 1.0, x, y, score ...]
        payload = [int(w), int(h), len(found), 1.0]
        for lm in found:
            for x, y in lm:
                payload.extend((x, y, 1.0))
        osc.send_message("/hands/arr", payload)

        # Silueta: si falla, se desactiva solo y las manos siguen andando
        if segmenter is not None and receiver.segmentar and cuadro % SILUETA_CADA == 0:
            try:
                osc.send_message("/silueta/arr", silueta_osc(segmenter, rgb))
            except Exception:
                log("ERROR en la silueta (se desactiva):\n" + traceback.format_exc())
                segmenter.close()
                segmenter = None

    hands.close()
    if segmenter is not None:
        segmenter.close()
    if hands_roi is not None:
        hands_roi.close()
    sock.close()
    log("fin")


try:
    main()
except Exception:
    log("ERROR:\n" + traceback.format_exc())