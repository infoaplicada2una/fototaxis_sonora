#include "ofApp.h"
#include <GLFW/glfw3.h> // maximizar la ventana
#include <algorithm>
#include <bitset>
#include <cstdlib>
#include <thread>
#include <vector>

// Puertos: tienen que ser los mismos que en tracker.py
static const int PUERTO_TCP = 9100; // por aca le mando las imagenes IR al tracker
static const int PUERTO_OSC = 3333; // por aca me devuelve las manos que encontro
static const char * IP_PLUGDATA = "127.0.0.1"; // Plugdata corre en la misma computadora
static const int PUERTO_PLUGDATA = 9000; // tiene que coincidir con [netreceive -u -b 9000]

// Gesto: la apertura va de 0 (puno) a 1 (mano abierta)
static const float UMBRAL_ABRIR = 0.65f; // tiene que superar esto para pasar a abierta
static const float UMBRAL_CERRAR = 0.35f; // tiene que bajar de esto para pasar a cerrada

// Distancia de la mano al sensor, en milimetros
static const float DIST_CERCA_MM = 700.0f;
static const float DIST_LEJOS_MM = 2200.0f;

// Tamanos de la lampara, en pixeles
static const float RADIO_FOCO = 14.0f;
static const float HALO_MIN = 90.0f;
static const float HALO_MAX = 280.0f;
static const float SUAVIZADO_HALO = 0.15f; // que tan rapido el halo llega a su tamano

// Tiempos, en segundos
static const float SEGS_MANO_VISIBLE = 0.25f; // cuanto espero antes de dar por perdida una mano

// Polillas y fisica
static const int CANTIDAD_POLILLAS = 100; // una de cada tres es grande
static const float INTENSIDAD_MIN = 300.0f; // atraccion de una lampara con la mano lejos
static const float INTENSIDAD_MAX = 1200.0f; // atraccion de una lampara con la mano cerca

// Sonido: radio de orbita alrededor de una lampara prendida
static const float DISTANCIA_ORBITA = 100.0f;
// Los cuatro volumenes siguientes estan calibrados para 100 polillas
static const float VOL_AMBIENTE = 0.0105f; // volumen del aleteo de cada polilla
static const float VOL_LEJOS = 0.007f; // aleteo con lampara, lejos de la luz
static const float VOL_ORBITA = 0.0014f; // aleteo en orbita
static const float VOL_POSADA = 0.0021f; // aleteo posada

// Sonido: zonas de la pantalla -> fundamental de cada lampara
static const float FRECUENCIA_BASE = 130.81f; // Hz de la nota 0 de la escala en la octava central
static const int ESCALA[] = { 0, 2, 4, 7, 9 }; // semitonos sobre la base
static const int CANT_NOTAS = sizeof(ESCALA) / sizeof(ESCALA[0]);
static const int NUM_OCTAVAS = 3; // zonas verticales
static const int OCTAVA_CENTRAL = 1; // cual de ellas es la de FRECUENCIA_BASE
static const float MARGEN_ZONA = 0.12f; // histeresis
static const float GLIDE = 0.12f; // que tan rapido se desliza la fundamental

// Sonido: parciales. Cada polilla en orbita es un armonico
static const float AMP_FUNDAMENTAL_LEJOS = 0.6f; // volumen de la fundamental
// Compensacion de volumen de la fundamental segun su nota
static const float COMP_GRAVE_HZ = FRECUENCIA_BASE * 0.5f;
static const float COMP_GRAVE_DB = 2.0f; // refuerzo leve
static const float COMP_MEDIO_HZ = FRECUENCIA_BASE;
static const float COMP_MEDIO_DB = 0.0f; // sin cambio
static const float COMP_AGUDO_HZ = FRECUENCIA_BASE * 3.364f; // la4 con la base en do3
static const float COMP_AGUDO_DB = -20.0f; // atenuacion fuerte (una decima parte de la fuerza)

// Ajuste fino por zona de la fundamental, en dB
static const float AJUSTE_ZONA_DB[NUM_OCTAVAS][CANT_NOTAS] = {
	{ 0, 0, 0, 0, 0 }, // octava de abajo
	{ 0, 0, 0, 0, 0 }, // octava central
	{ 0, 0, -6, -6, -6 } // octava de arriba: mi
};

static const float AMP_PARCIAL = 0.4f; // volumen del parcial n = AMP_PARCIAL / raiz(n)
static const float FREQ_PARCIAL_MAX = 10000.0f; // tope de frecuencia de los parciales

static const float COEF_ARRASTRE = 0.05f; // que tan "espeso" es el aire
static const float INTENSIDAD_RUIDO = 2.2f; // cuanto se desvia su vuelo por el ruido de Perlin
static const float INTENSIDAD_ONDULACION = 4.6f; // cuanto zigzaguean al volar hacia la luz

// Expulsion de la orbita
static const float RADIO_EXPULSION = 260.0f;
static const float FACTOR_EXPULSION = 1.5f; // fuerza con que la aleja

// --- Pantalla de inicio
static const bool POEMA_NEGRITA = true;
static const bool GUIA_NEGRITA = false;
static const char * TEXTO_POEMA = "La noche campestre canta bajito y guarda sus alas para quien traiga luz.";
static const char * TEXTO_GUIA = "Parate frente al sensor con tus manos abiertas para iluminar.";
static const float SEGS_MANO_ABIERTA = 0.8f; // una mano abierta tiene
static const float SEGS_ENTRADA = 2.0f; // en este tiempo el texto se desvanece
static const float SEGS_SALIDA = 3.0f; // fade de salida al reposo
static const float SEGS_REPOSO = 60.0f; // sin presencia vuelve al reposo

// --- Depredadores
static const float SEGS_ENTRE_DEPREDADORES = 60.0f; // pausa entre depredadores
static const float SEGS_DEPREDADOR = 30.0f; // cuanto tiempo se queda en pantalla
static const float HUIDA_ALCANCE_PX = 520.0f; // alcance de la huida
static const float HUIDA_ACEL = 5.0f; // aceleracion de la huida

static const float COSTO_LAMPARA_LIBRE = 0.25f; // costo de una lampara libre

// Que mano maneja cada lampara
static const float PUERTA_MIN = 0.12f;
static const float PUERTA_VEL = 2.0f; // cuanto crece por segundo sin verla
static const float PUERTA_MAX = 0.4f;
static const float DUPLICADA_PALMAS = 0.7f; // distancia minima entre dos manos distintas
static const float SEPARACION_MIN_LAMPARAS_PX = 120.0f; // separacion minima entre lamparas

// Salto maximo de una mano entre detecciones
static const float SALTO_MAX_PX = 400.0f;

// Movimiento de la lampara
static const float SEGS_SEGUIMIENTO = 0.10f; // cuanto tarda en alcanzar a la mano
static const float SEGS_INERCIA = 0.25f; // frenado al perder la mano
static const float VEL_LAMPARA_MAX = 1500.0f; // px/s: tope de la velocidad que conserva

// Los mensajes OSC traen algunos valores como entero y otros como decimal
static float argF(ofxOscMessage & m, int i) {
	switch (m.getArgType(i)) {
	case OFXOSC_TYPE_INT32:
		return (float)m.getArgAsInt32(i);
	case OFXOSC_TYPE_INT64:
		return (float)m.getArgAsInt64(i);
	case OFXOSC_TYPE_DOUBLE:
		return (float)m.getArgAsDouble(i);
	default:
		return m.getArgAsFloat(i);
	}
}

// Zona en la que cae un valor de 0 a 1
static int zonaConHisteresis(float v01, int cantidad, int actual) {
	float v = ofClamp(v01, 0.0f, 0.9999f) * cantidad;
	if (actual >= 0 && v > actual - MARGEN_ZONA && v < actual + 1 + MARGEN_ZONA) return actual;
	return (int)v;
}

// Cuanto hay que multiplicar el volumen de la fundamental segun su frecuencia
static float compensacionFundamental(float hz) {
	float octava = log2f(hz);
	float grave = log2f(COMP_GRAVE_HZ);
	float medio = log2f(COMP_MEDIO_HZ);
	float agudo = log2f(COMP_AGUDO_HZ);
	float db = octava < medio ? ofMap(octava, grave, medio, COMP_GRAVE_DB, COMP_MEDIO_DB, true)
							  : ofMap(octava, medio, agudo, COMP_MEDIO_DB, COMP_AGUDO_DB, true);
	return powf(10.0f, db / 20.0f);
}

// Paneo estereo de potencia constante
static void gananciasEstereo(float pan, float volumen, float & izq, float & der) {
	float angulo = (ofClamp(pan, -1.0f, 1.0f) + 1.0f) * 0.25f * PI; // de 0 a PI/2
	izq = volumen * cosf(angulo);
	der = volumen * sinf(angulo);
}

// =====================================================================
// Arranque
// =====================================================================

void ofApp::setup() {
	ofSetVerticalSync(true);
	ofSetFrameRate(30); // la Kinect entrega 30 cuadros por segundo
	ofSetCircleResolution(48); // circulos suaves

	// Abro la Kinect usando el infrarrojo y la profundidad
	kinect.setRegistration(false);
	kinect.init(true, true, false);
	kinect.open();
	angle = 0;
	kinect.setCameraTiltAngle(angle);

	// Me pongo a escuchar las manos que me manda el tracker
	receiver.setup(PUERTO_OSC);
	sender.setup(IP_PLUGDATA, PUERTO_PLUGDATA); // el destino de los datos de sonido
	server.setup(PUERTO_TCP, true);

	// Estado inicial: todo apagado y las lamparas en el centro de la pantalla
	showDebug = false;
	showProfundidad = false;
	showTextos = true;
	pantallaCompleta = false;
	maximizarEn = 0;
	trackerMissing = false;
	enReposo = true; // arranca la pantalla de inicio
	obra = 0;
	segsManoAbierta = 0;
	segsSinPresencia = 0;
	fuentesListas = false;
	brillo = 0.0f;
	paisaje.setup(ofGetWidth(), ofGetHeight()); // genera el campo de fondo para el tamano actual
	cargarFuentes();
	for (int i = 0; i < 2; i++) {
		luz[i] = 0.0f;
		radioHalo[i] = HALO_MIN;
		lamparaPos[i].set(ofGetWidth() * (i == 0 ? 0.35f : 0.65f), ofGetHeight() * 0.5f);
		zonaNota[i] = -1;
		zonaOctava[i] = -1;
		fundamentalHz[i] = FRECUENCIA_BASE;
		fundamentalSuave[i] = FRECUENCIA_BASE;
		ajusteDb[i] = 0.0f;
	}

	// --- Mundo fisico (box2d)
	box2d.init(); // inicializo el mundo
	box2d.setFPS(30); // igual que la app (30 cuadros)
	box2d.getWorld()->SetContinuousPhysics(true); // colision continua: un cuerpo rapido no atraviesa
	box2d.setGravity(0, 0); // vista desde arriba
	box2d.createBounds(); // paredes en los bordes de la ventana

	// --- Focos fisicos: uno por lampara
	for (int i = 0; i < 2; i++) {
		focos[i].setPhysics(0, 0.5, 0.0);
		focos[i].setup(box2d.getWorld(), lamparaPos[i].x, lamparaPos[i].y, RADIO_FOCO);
		focoSolido[i] = true; // empieza sin filtro
	}

	silueta.setup(box2d); // la silueta de la persona

	// --- Polillas: una de cada tres es grande
	for (int i = 0; i < CANTIDAD_POLILLAS; i++) {
		int tipo = 1; // por defecto chica
		if (i % 3 == 0) tipo = 0; // cada tres, una grande

		auto p = make_shared<Polilla>(box2d, ofRandom(ofGetWidth()), ofRandom(ofGetHeight()), tipo);
		polillas.push_back(p);
	}

	// --- Depredadores: los dos existen siempre pero apagados
	buho = std::make_unique<Buho>(box2d);
	for (auto & sapo : sapos)
		sapo = std::make_unique<Sapo>(box2d);
	buho->luzEn = [this](glm::vec2 punto) { return iluminacion(punto); };
	for (auto & sapo : sapos)
		sapo->luzEn = buho->luzEn;
	sonidoDepredador = nullptr;
	ultimoFueBuho = false;
	repeticiones = 0;
	segsSinDepredador = 0;

	// Cierro cualquier tracker viejo que haya quedado y abro uno nuevo
	restartTracker();
}

// Abro el tracker de Python escondido
void ofApp::launchTracker() {
	std::string dir = ofToDataPath("tracker", true);
	ofStringReplace(dir, "/", "\\");
	std::string py = dir + "\\venv\\Scripts\\pythonw.exe";
	std::string script = dir + "\\tracker.py";

	// Si falta algo, avisa en pantalla y no sigue
	if (!ofFile::doesFileExist(py, false) || !ofFile::doesFileExist(script, false)) {
		trackerMissing = true;
		ofLogError() << "Falta instalar el tracker: ejecuta bin/data/tracker/setup_tracker.bat";
		return;
	}
	std::string cmd = "start \"\" \"" + py + "\" \"" + script + "\"";
	std::system(cmd.c_str());
}

// Reinicio el reconocimiento de manos
void ofApp::restartTracker() {
	if (reiniciando.exchange(true)) return; // ya hay un reinicio en curso
	trackerMissing = false;
	server.disconnectAllClients();
	std::thread([this]() {
		std::system("powershell -NoProfile -Command \"Get-CimInstance Win32_Process | Where-Object { $_.Name -eq 'pythonw.exe' -and $_.CommandLine -like '*tracker.py*' } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }\"");
		relanzarTracker = true;
	}).detach();
}

// =====================================================================
// Cada cuadro: calculos
// =====================================================================

void ofApp::update() {
	// Si ya termine de cerrar los trackers viejos, abro uno nuevo
	if (relanzarTracker.exchange(false)) {
		launchTracker();
		reiniciando = false;
	}

	// Le pido a la Kinect los datos nuevos
	kinect.update();

	// Si la vista de camara esta prendida, paso la imagen IR a una textura
	if (showDebug && kinect.isFrameNew()) {
		const ofPixels & ir = imagenIR();
		if (ir.isAllocated()) irTex.loadData(ir);
	}

	// Lo mismo con la vista de profundidad
	if (showProfundidad && kinect.isFrameNewDepth()) actualizarProfundidad();

	// Si acabo de salir del fullscreen, espero unos cuadros y maximizo la ventana
	if (maximizarEn > 0 && --maximizarEn == 0) {
		auto win = std::dynamic_pointer_cast<ofAppGLFWWindow>(ofGetCurrentWindow());
		if (win) glfwMaximizeWindow(win->getGLFWWindow());
	}

	// Si hay un tracker conectado y la Kinect tiene una imagen nueva, se la mando
	if (kinect.isFrameNew() && server.getNumClients() > 0) {
		sendFrameToTracker();
	}

	// Leo todo lo que me mando el tracker desde el ultimo cuadro
	while (receiver.hasWaitingMessages()) {
		ofxOscMessage m;
		receiver.getNextMessage(m);
		if (m.getAddress() == "/hands/arr") processHands(m);
		else if (m.getAddress() == "/silueta/arr") processSilueta(m);
	}

	// Reposo o obra: decide en cual estoy y cuanto de la obra se ve
	float dt = ofClamp(ofGetLastFrameTime(), 0.001f, 0.1f);
	actualizarFase(dt);

	// El fondo (viento, bruma) siempre se mueve
	if (obra > 0.0f) {
		updateLamps();
		updateZonas();
	}
	updateFondo();
	paisaje.update(ofGetElapsedTimef(), brillo, lamparaPos, luz, radioHalo); // viento, bruma y luz de las lamparas

	// Reposo: nada se mueve ni suena
	if (obra <= 0.0f) {
		if (ofGetFrameNum() % 15 == 0) enviarPlugdata();
		return;
	}

	// Silueta de la persona
	silueta.update(kinect);
	silueta.actualizarPolillas(polillas);

	// Depredadores: el que esta en pantalla caza, choca con la silueta
	actualizarDepredadores(dt);

	// Fisica: primero los focos
	updateFocos();
	updatePolillas();
	box2d.update();
	for (auto & polilla : polillas) {
		polilla->update();
	}

	// Sonido: con las polillas ya en su lugar nuevo, veo quien orbita a quien
	updateOrbitas();
	enviarPlugdata();
}

// La imagen IR de la Kinect, siempre en un solo canal
const ofPixels & ofApp::imagenIR() {
	const ofPixels & pix = kinect.getPixels();
	if (!pix.isAllocated() || pix.getNumChannels() == 1) return pix;
	irGris = pix;
	irGris.setImageType(OF_IMAGE_GRAYSCALE);
	return irGris;
}

// Armo un paquete con la imagen IR y se lo mando al tracker por TCP
void ofApp::sendFrameToTracker() {
	const ofPixels & ir = imagenIR();
	if (!ir.isAllocated()) return;

	uint16_t w = (uint16_t)ir.getWidth();
	uint16_t h = (uint16_t)ir.getHeight();
	sendBuf.resize(5 + w * h);
	memcpy(&sendBuf[0], &w, 2);
	memcpy(&sendBuf[2], &h, 2);
	sendBuf[4] = (silueta.usaProfundidad() || obra <= 0.0f) ? 0 : 1; // en reposo tampoco hace falta
	memcpy(&sendBuf[5], ir.getData(), w * h);

	server.sendRawBytesToAll(sendBuf.data(), (int)sendBuf.size());
}

// Una mano esta "visible" si el tracker la encontro hace muy poco
bool ofApp::manoVisible(int i) const {
	return (ofGetElapsedTimef() - hands[i].lastSeen) < SEGS_MANO_VISIBLE;
}

// Una lampara existe mientras tiene luz
bool ofApp::lampActiva(int i) const {
	return luz[i] > 0.02f;
}

// Interpreto el mensaje con las manos que encontro el tracker
void ofApp::processHands(ofxOscMessage & m) {
	int nArgs = m.getNumArgs();
	if (nArgs < 4) return;

	float imgW = argF(m, 0);
	float imgH = argF(m, 1);
	int n = std::min((int)argF(m, 2), 2); // me quedo con 2 manos como maximo
	n = std::min(n, (nArgs - 4) / 63); // y no leo mas datos de los que llegaron

	// Lo que voy a calcular de cada mano detectada
	struct Found {
		ofVec2f palm; // centro de la palma
		float size; // lo que mide la palma en la imagen
		float apertura;
		float distMM;
		bool distValid;
	};
	Found found[2];
	int cantidad = 0;

	int kw = (int)kinect.getWidth();
	int kh = (int)kinect.getHeight();

	for (int h = 0; h < n; h++) {
		int base = 4 + h * 63; // donde empiezan los datos de esta mano

		// Lee el punto numero 'id' de esta mano tal como lo ve la camara
		auto P = [&](int id) {
			return ofVec2f(argF(m, base + id * 3), argF(m, base + id * 3 + 1));
		};
		// Distancia en pixeles de la imagen entre dos puntos
		auto D = [&](int a, int b) {
			return ((P(a) - P(b)) * ofVec2f(imgW, imgH)).length();
		};

		// Referencia de escala: largo de la palma
		float handSize = D(0, 9);
		if (handSize < 1.0f) continue;

		// Que tan abierta esta la mano, de 0 a 1, mirando dedo por dedo
		const int puntas[4] = { 8, 12, 16, 20 };
		const int medios[4] = { 6, 10, 14, 18 };
		float apertura = 0;
		for (int k = 0; k < 4; k++) {
			float dMedio = D(0, medios[k]);
			if (dMedio < 1.0f) continue;
			apertura += ofMap(D(0, puntas[k]) / dMedio, 0.95f, 1.3f, 0.0f, 1.0f, true);
		}
		apertura /= 4.0f;

		Found & f = found[cantidad++];
		f.palm = ofVec2f(1.0f - P(9).x, P(9).y); // aca se espeja: la lampara va donde se ve la mano
		f.size = handSize;
		f.apertura = apertura;

		// Distancia al sensor
		const int palma[5] = { 0, 5, 9, 13, 17 };
		float muestras[45]; // 5 puntos x 9 pixeles
		int cantMuestras = 0;
		for (int k = 0; k < 5; k++) {
			ofVec2f p = P(palma[k]);
			int cx = (int)(p.x * kw);
			int cy = (int)(p.y * kh);
			for (int oy = -2; oy <= 2; oy += 2) {
				for (int ox = -2; ox <= 2; ox += 2) {
					int sx = std::max(0, std::min(kw - 1, cx + ox));
					int sy = std::max(0, std::min(kh - 1, cy + oy));
					float d = kinect.getDistanceAt(sx, sy); // en milimetros, 0 = sin dato
					if (d > 300 && d < 5000) muestras[cantMuestras++] = d;
				}
			}
		}
		f.distValid = cantMuestras >= 8; // necesito suficientes puntos para fiarme
		f.distMM = 0;
		if (f.distValid) {
			int idx = cantMuestras / 3; // la mano es lo mas cercano
			std::nth_element(muestras, muestras + idx, muestras + cantMuestras);
			f.distMM = muestras[idx];
		}
	}

	// Una misma mano detectada dos veces
	if (cantidad == 2) {
		float dx = (found[0].palm.x - found[1].palm.x) * imgW;
		float dy = (found[0].palm.y - found[1].palm.y) * imgH;
		if (sqrtf(dx * dx + dy * dy) < DUPLICADA_PALMAS * std::max(found[0].size, found[1].size)) cantidad = 1;
	}

	if (cantidad == 0) return; // no hay manos: las lamparas se apagan solas

	// ---- Decido a que lampara va cada mano
	bool estaba[2] = { manoVisible(0), manoVisible(1) };
	bool activa[2] = { estaba[0] || lampActiva(0), estaba[1] || lampActiva(1) }; // ocupada: sigue a una mano o todavia se esta apagando

	// "Costo" de poner una mano en una lampara
	float ahora = ofGetElapsedTimef();
	auto costo = [&](const Found & f, int s) {
		if (!activa[s]) return COSTO_LAMPARA_LIBRE + 0.05f * fabsf(f.palm.x - (s == 0 ? 0.25f : 0.75f));
		float distancia = f.palm.distance(hands[s].palm);
		float puerta = std::min(PUERTA_MIN + PUERTA_VEL * (ahora - hands[s].lastSeen), PUERTA_MAX);
		return distancia <= puerta ? distancia * 0.5f : 1.0f + distancia;
	};

	// Elijo el reparto mas barato
	int slot[2] = { 0, 1 }; // slot[i] = lampara de la mano detectada i
	if (cantidad == 1) {
		slot[0] = (costo(found[0], 0) <= costo(found[0], 1)) ? 0 : 1;
	} else if (costo(found[0], 1) + costo(found[1], 0) < costo(found[0], 0) + costo(found[1], 1)) {
		slot[0] = 1; // cruzado: la primera mano va a la lampara 1
		slot[1] = 0;
	}

	// ---- Actualizo cada lampara con los datos de su mano
	float now = ofGetElapsedTimef();
	for (int i = 0; i < cantidad; i++) {
		HandInfo & hi = hands[slot[i]];
		bool nueva = !estaba[slot[i]]; // true si la mano acaba de aparecer

		hi.palm = found[i].palm;
		hi.lastSeen = now;

		// Suavizo la apertura
		hi.ratio = nueva ? found[i].apertura : ofLerp(hi.ratio, found[i].apertura, 0.35f);

		// Paso a abierta o cerrada con histeresis
		if (nueva)
			hi.open = hi.ratio > 0.5f;
		else if (hi.open && hi.ratio < UMBRAL_CERRAR)
			hi.open = false;
		else if (!hi.open && hi.ratio > UMBRAL_ABRIR)
			hi.open = true;

		// Distancia: la suavizo, y si me falta el dato unos cuadros sigo usando el ultimo
		if (nueva) {
			hi.distValid = false;
			hi.distMiss = 0;
		}
		if (found[i].distValid) {
			hi.distMM = hi.distValid ? ofLerp(hi.distMM, found[i].distMM, 0.3f) : found[i].distMM;
			hi.distValid = true;
			hi.distMiss = 0;
		} else if (++hi.distMiss > 10) {
			hi.distValid = false;
		}
		hi.proximity = hi.distValid ? ofMap(hi.distMM, DIST_LEJOS_MM, DIST_CERCA_MM, 0.0f, 1.0f, true) : 0.0f;
	}
}

// Interpreto los contornos de la persona que manda el tracker
void ofApp::processSilueta(ofxOscMessage & m) {
	if (silueta.usaProfundidad() || obra <= 0.0f) return; // en reposo no hay silueta

	std::vector<ofPolyline> contornos;
	int nArgs = m.getNumArgs();
	int i = 0;
	int cantidad = nArgs > 0 ? (int)argF(m, i++) : 0;
	for (int c = 0; c < cantidad && i < nArgs; c++) {
		int puntos = (int)argF(m, i++);
		if (puntos < 3 || i + puntos * 2 > nArgs) break; // mensaje incompleto
		ofPolyline contorno;
		for (int p = 0; p < puntos; p++, i += 2) {
			contorno.addVertex((1.0f - argF(m, i)) * ofGetWidth(), argF(m, i + 1) * ofGetHeight());
		}
		contornos.push_back(contorno);
	}
	silueta.cargarContornos(contornos); // sin contornos = no hay nadie
}

// Sigue a 'destino' como un resorte amortiguado
static void seguir(ofVec2f & pos, ofVec2f & vel, const ofVec2f & destino, float tiempo, float dt) {
	float omega = 2.0f / tiempo;
	float x = omega * dt;
	float freno = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
	ofVec2f cambio = pos - destino;
	ofVec2f temp = (vel + cambio * omega) * dt;
	vel = (vel - temp * omega) * freno;
	pos = destino + (cambio + temp) * freno;
}

// Cada mano es una lampara
void ofApp::updateLamps() {
	float dt = ofClamp(ofGetLastFrameTime(), 0.001f, 0.1f);

	// Dos lamparas nunca pueden estar en la misma mano
	bool suprimida[2] = { false, false };
	if (luz[0] > 0.05f && luz[1] > 0.05f && lamparaPos[0].distance(lamparaPos[1]) < SEPARACION_MIN_LAMPARAS_PX) suprimida[luz[0] < luz[1] ? 0 : 1] = true;

	for (int i = 0; i < 2; i++) {
		const HandInfo & hi = hands[i];
		bool visible = manoVisible(i);
		bool salto = false;

		if (visible) {
			ofVec2f destino(hi.palm.x * ofGetWidth(), hi.palm.y * ofGetHeight());

			// Cuanto se movio la mano desde la deteccion anterior
			float distancia = destino.distance(lamparaSigue[i] ? ultimoDestino[i] : lamparaPos[i]);
			ultimoDestino[i] = destino;

			if (luz[i] < 0.05f && (!lamparaSigue[i] || distancia > SALTO_MAX_PX)) {
				// Apagada (no se ve) y la mano acaba de aparecer, o dio un salto enorme
				lamparaPos[i] = destino;
				lamparaVel[i].set(0, 0);
			} else if (distancia > SALTO_MAX_PX) {
				// Prendida y salto enorme
				salto = true;
			} else {
				seguir(lamparaPos[i], lamparaVel[i], destino, SEGS_SEGUIMIENTO, dt);
			}
		} else {
			// Perdi la mano: la lampara sigue de largo con la velocidad que llevaba
			if (lamparaVel[i].length() > VEL_LAMPARA_MAX) lamparaVel[i] *= VEL_LAMPARA_MAX / lamparaVel[i].length();
			lamparaPos[i] += lamparaVel[i] * dt;
			lamparaVel[i] *= exp(-dt / SEGS_INERCIA);
			lamparaPos[i].x = ofClamp(lamparaPos[i].x, 0, ofGetWidth());
			lamparaPos[i].y = ofClamp(lamparaPos[i].y, 0, ofGetHeight());
		}

		// El brillo se acerca de a poco a 1 (prendida) o a 0 (apagada)
		float objetivo = (visible && hi.open && !salto && !suprimida[i]) ? 1.0f : 0.0f;
		luz[i] += (objetivo - luz[i]) * (suprimida[i] ? 0.35f : 0.15f);
		lamparaSigue[i] = visible;

		// El halo crece o se achica segun la cercania
		if (visible && hi.distValid) {
			float radioObjetivo = ofMap(hi.proximity, 0.0f, 1.0f, HALO_MIN, HALO_MAX);
			radioHalo[i] += (radioObjetivo - radioHalo[i]) * SUAVIZADO_HALO;
		}
	}
}

// El fondo se aclara si hay al menos una mano abierta y se oscurece
void ofApp::updateFondo() {
	bool algunaAbierta = false;
	for (int i = 0; i < 2; i++) {
		if (manoVisible(i) && hands[i].open) algunaAbierta = true;
	}
	brillo = ofLerp(brillo, algunaAbierta ? 1.0f : 0.0f, 0.08f);
}

// =====================================================================
// Polillas y fisica
// =====================================================================

// Cuanta atraccion tiene la lampara i
float ofApp::intensidadLampara(int i) const {
	return ofMap(radioHalo[i], HALO_MIN, HALO_MAX, INTENSIDAD_MIN, INTENSIDAD_MAX, true);
}

// Muevo cada foco fisico a donde esta su lampara
void ofApp::updateFocos() {
	for (int i = 0; i < 2; i++) {
		focos[i].setPosition(lamparaPos[i].x, lamparaPos[i].y);

		bool solido = luz[i] > 0.5f;
		if (solido != focoSolido[i]) { // solo toco el filtro cuando cambia
			focoSolido[i] = solido;

			// b2Filter decide con quien colisiona
			b2Filter filtro;
			filtro.maskBits = solido ? 0xFFFF : 0x0000;
			focos[i].setFilterData(filtro);
		}
	}
}

// Aplico a cada polilla todas las fuerzas del vuelo
void ofApp::updatePolillas() {
	// El brillo del fondo dice si hay alguna mano abierta
	float nerviosismo = ofMap(brillo, 0, 1, 0.5, 1.0);

	// Lo que depende de cada lampara se calcula una sola vez por cuadro
	bool activa[2];
	glm::vec2 posLampara[2];
	float intensidadBase[2];
	float intensidadMax = 800;
	for (int i = 0; i < 2; i++) {
		activa[i] = lampActiva(i);
		posLampara[i] = glm::vec2(lamparaPos[i].x, lamparaPos[i].y);
		intensidadBase[i] = intensidadLampara(i) * luz[i]; // atrae mas cuanto mas prendida esta
		if (activa[i]) intensidadMax = std::max(intensidadMax, intensidadLampara(i));
	}

	// Que tan activas vuelan
	float actividad = ofLerp(ofMap(brillo, 0, 1, 0.35, 1.0), 1.0f, silueta.getEnergia()) * ofClamp(sqrt(intensidadMax / 800.0), 0.7, 1.6);

	// Y segun la agitacion de la persona
	actividad *= silueta.factorVelocidad();

	float ahora = ofGetElapsedTimef();

	for (auto & polilla : polillas) {
		if (polilla->estaComida() || polilla->estaPosada()) continue; // comida, o quieta sobre la silueta
		bool aterrizando = polilla->getSlot() >= 0; // va hacia la silueta
		glm::vec2 posicion = polilla->getPosition();

		// Huida del depredador
		if (!aterrizando) {
			for (auto * depredador : activos) {
				glm::vec2 lejos = posicion - glm::vec2(depredador->getPosition());
				float distancia = glm::length(lejos);
				if (distancia > 0.001f && distancia < HUIDA_ALCANCE_PX)
					polilla->empujar(lejos / distancia, HUIDA_ACEL * depredador->getPresencia() * (1.0f - distancia / HUIDA_ALCANCE_PX));
			}
		}

		// Cercania de 0 a 1 a la lampara mas cercana
		float cercania = 0;
		for (int i = 0; i < 2; i++) {
			if (!activa[i] || polilla->estaBloqueada(i, ahora)) continue;
			cercania = std::max(cercania, 1 - ofClamp(glm::distance(posicion, posLampara[i]) / 350, 0, 1));
		}
		polilla->setCercania(cercania);

		// 1) Atraccion de las lamparas prendidas, desde cualquier punto de la pantalla
		for (int i = 0; i < 2; i++) {
			if (!activa[i] || aterrizando) continue;

			// Cooldown: la lampara no la atrae
			float intensidad = intensidadBase[i];
			if (polilla->estaBloqueada(i, ahora)) {
				if (glm::distance(posicion, posLampara[i]) < RADIO_EXPULSION)
					intensidad = -INTENSIDAD_MAX * FACTOR_EXPULSION; // empuje fijo y fuerte
				else
					intensidad = 0.0f; // lejos de la lampara
			}
			polilla->atraerHacia(posLampara[i], intensidad);
		}

		// 2) Arrastre
		polilla->aplicarArrastre(COEF_ARRASTRE);

		// 3) a 5) El vuelo propio
		if (!aterrizando) {
			// 3) Impulso de las alas
			float ritmo = ofMap(cercania, 0, 0.4, 0.3, 1.0, true);
			polilla->aplicarImpulso(COEF_ARRASTRE, actividad * ritmo);

			// 4) Ruido de Perlin
			polilla->aplicarRuido(INTENSIDAD_RUIDO * (1 + 0.5 * cercania) * nerviosismo);

			// 5) Ondulacion (ruido de Perlin de costado)
			polilla->aplicarOndulacion(INTENSIDAD_ONDULACION * ofMap(cercania, 0.2, 0.5, 1.0, 0.0, true) * nerviosismo);
		}

		// 6) Paredes suaves
		polilla->evitarBordes(ofGetWidth(), ofGetHeight());

	}
}

// Veo en que zona de la pantalla esta cada lampara y calculo su fundamental
void ofApp::updateZonas() {
	for (int i = 0; i < 2; i++) {
		if (!lampActiva(i)) {
			zonaNota[i] = -1; // la proxima vez que aparezca arranca sin zona previa
			zonaOctava[i] = -1;
			continue;
		}
		bool nueva = (zonaNota[i] < 0);

		float x01 = lamparaPos[i].x / ofGetWidth();
		float y01 = 1.0f - lamparaPos[i].y / ofGetHeight(); // arriba = 1 = agudo
		zonaNota[i] = zonaConHisteresis(x01, CANT_NOTAS, zonaNota[i]);
		zonaOctava[i] = zonaConHisteresis(y01, NUM_OCTAVAS, zonaOctava[i]);

		float semitonos = ESCALA[zonaNota[i]] + 12.0f * (zonaOctava[i] - OCTAVA_CENTRAL);
		fundamentalHz[i] = FRECUENCIA_BASE * powf(2.0f, semitonos / 12.0f);

		// Ajuste de volumen de la zona
		float ajusteObjetivo = AJUSTE_ZONA_DB[zonaOctava[i]][zonaNota[i]];
		ajusteDb[i] = nueva ? ajusteObjetivo : ofLerp(ajusteDb[i], ajusteObjetivo, GLIDE);

		// Glide: me deslizo hacia la nota nueva en escala logaritmica
		if (nueva) {
			fundamentalSuave[i] = fundamentalHz[i];
		} else {
			float logActual = log2f(fundamentalSuave[i]);
			float logObjetivo = log2f(fundamentalHz[i]);
			fundamentalSuave[i] = powf(2.0f, ofLerp(logActual, logObjetivo, GLIDE));
		}
	}
}

// Un numero es "suave" si sus unicos factores primos son 2, 3 y 5
static bool armonicoConsonante(int n) {
	while (n % 2 == 0)
		n /= 2;
	while (n % 3 == 0)
		n /= 3;
	while (n % 5 == 0)
		n /= 5;
	return n == 1;
}

// Primer armonico consonante
int ofApp::armonicoLibre(int lampara) {
	const size_t MAX_ARMONICO = 2048;
	std::bitset<MAX_ARMONICO> usado; // en la pila: no reserva memoria
	for (auto & polilla : polillas) {
		if (polilla->getLampOrbita() == lampara && polilla->getParcial() < (int)MAX_ARMONICO) {
			usado[polilla->getParcial()] = true;
		}
	}
	for (int n = 2; n < (int)MAX_ARMONICO; n++) {
		if (armonicoConsonante(n) && !usado[n]) return n;
	}
	return (int)MAX_ARMONICO - 1; // no pasa nunca
}

// Decido, polilla por polilla
void ofApp::updateOrbitas() {
	float ahora = ofGetElapsedTimef();

	bool prendida[2];
	for (int i = 0; i < 2; i++) {
		prendida[i] = luz[i] > 0.5f;
	}

	for (auto & polilla : polillas) {
		// Una comida no orbita
		if (polilla->estaComida()) {
			polilla->suavizarGanancia();
			continue;
		}

		// Una que va hacia la silueta no orbita
		if (polilla->getSlot() >= 0) {
			polilla->salirDeOrbita(ahora);
			polilla->suavizarGanancia();
			continue;
		}

		glm::vec2 posicion = polilla->getPosition();
		int l = polilla->getLampOrbita();

		if (l >= 0) {
			float d = glm::distance(posicion, glm::vec2(lamparaPos[l].x, lamparaPos[l].y));
			if (!prendida[l] || d > DISTANCIA_ORBITA * 1.2f) {
				polilla->salirDeOrbita(ahora);
			} else if (polilla->tiempoCumplido(ahora)) {
				polilla->expulsar(ahora);
			}
		} else {
			int mejor = -1;
			float mejorDist = DISTANCIA_ORBITA;
			for (int i = 0; i < 2; i++) {
				if (!prendida[i] || polilla->estaBloqueada(i, ahora)) continue;
				float d = glm::distance(posicion, glm::vec2(lamparaPos[i].x, lamparaPos[i].y));
				if (d < mejorDist) {
					mejorDist = d;
					mejor = i;
				}
			}
			if (mejor >= 0) {
				polilla->entrarEnOrbita(mejor, armonicoLibre(mejor), ahora);
			}
		}

		polilla->suavizarGanancia();
	}
}

// Le mando a Plugdata lo que necesita para hacer el sonido
void ofApp::enviarPlugdata() {
	// Una lampara cuenta para el sonido si se ve y esta prendida
	bool hayLuz = false;
	for (int i = 0; i < 2; i++) {
		if (luz[i] > 0.5f) hayLuz = true;
	}

	float mitadAncho = ofGetWidth() * 0.5f;

	for (int i = 0; i < (int)polillas.size(); i++) {
		auto & polilla = polillas[i];
		glm::vec2 posicion = polilla->getPosition();

		// --- /polilla: paneo segun la posicion en x
		float pan = ofClamp((posicion.x - mitadAncho) / mitadAncho, -1.0f, 1.0f);

		// Volumen del aleteo
		float volumen = VOL_AMBIENTE;
		if (hayLuz) {
			volumen = polilla->getEnOrbita() ? VOL_ORBITA : VOL_LEJOS;
		}
		if (polilla->estaPosada()) volumen = VOL_POSADA;
		if (polilla->estaComida()) volumen = 0.0f;
		volumen *= obra; // en reposo (obra = 0) no suenan

		ofxOscMessage msgPolilla;
		msgPolilla.setAddress("/polilla");
		msgPolilla.addIntArg(i); // numero de polilla
		msgPolilla.addIntArg(polilla->getTipo()); // 0 = grande, 1 = chica
		msgPolilla.addFloatArg(pan);
		msgPolilla.addFloatArg(volumen);
		sender.sendMessage(msgPolilla, false);

		// --- /parcial: el armonico de esta polilla
		if (polilla->getGanancia() > 0.0f || polilla->getVozAbierta()) {
			int l = polilla->getLampSonido();
			int n = polilla->getParcial();
			float freq = n * fundamentalSuave[l]; // el parcial n es n veces la fundamental

			// Cuanto mas alto el numero, mas bajito
			float amp = polilla->getGanancia() * luz[l] * (AMP_PARCIAL / sqrtf((float)n));
			amp *= ofMap(freq, FREQ_PARCIAL_MAX * 0.7f, FREQ_PARCIAL_MAX, 1.0f, 0.0f, true);

			// Espacializacion: suena en la posicion de la polilla
			float distLampara = glm::distance(posicion, glm::vec2(lamparaPos[l].x, lamparaPos[l].y));
			amp *= ofMap(distLampara, 0.0f, DISTANCIA_ORBITA * 1.2f, 1.0f, 0.6f, true);
			amp *= obra;

			float gIzq, gDer;
			gananciasEstereo(pan, amp, gIzq, gDer);

			ofxOscMessage msgParcial;
			msgParcial.setAddress("/parcial");
			msgParcial.addIntArg(i); // voz = numero de polilla
			msgParcial.addIntArg(l); // de que lampara es parcial
			msgParcial.addIntArg(n); // numero de armonico
			msgParcial.addFloatArg(freq); // Hz
			msgParcial.addFloatArg(gIzq);
			msgParcial.addFloatArg(gDer);
			sender.sendMessage(msgParcial, false);

			polilla->setVozAbierta(polilla->getGanancia() > 0.0f);
		}
	}

	// --- /lampara: una por mano
	for (int i = 0; i < 2; i++) {
		bool activa = lampActiva(i);

		// La fundamental suena segun el brillo de la lampara
		float amp = activa ? luz[i] * ofMap(hands[i].proximity, 0.0f, 1.0f, AMP_FUNDAMENTAL_LEJOS, 1.0f, true) * compensacionFundamental(fundamentalSuave[i]) * powf(10.0f, ajusteDb[i] / 20.0f) : 0.0f;
		amp *= obra;
		float panLampara = ofClamp(lamparaPos[i].x / mitadAncho - 1.0f, -1.0f, 1.0f);
		float gIzq, gDer;
		gananciasEstereo(panLampara, amp, gIzq, gDer);

		ofxOscMessage msgLampara;
		msgLampara.setAddress("/lampara");
		msgLampara.addIntArg(i); // 0 = mano izquierda
		msgLampara.addIntArg(activa ? 1 : 0); // 1 si la lampara esta en pantalla
		msgLampara.addFloatArg(luz[i]); // 0 = apagada, 1 = prendida
		msgLampara.addFloatArg(lamparaPos[i].x / ofGetWidth()); // x de 0 (izquierda) a 1 (derecha)
		msgLampara.addFloatArg(lamparaPos[i].y / ofGetHeight()); // y de 0 (arriba) a 1 (abajo)
		msgLampara.addFloatArg(activa ? hands[i].proximity : 0.0f); // z: 0 = lejos del sensor
		msgLampara.addFloatArg(fundamentalSuave[i]); // Hz de la fundamental
		msgLampara.addFloatArg(gIzq); // ganancia del canal izquierdo
		msgLampara.addFloatArg(gDer); // ganancia del canal derecho
		sender.sendMessage(msgLampara, false);
	}
}

// =====================================================================
// Pantalla de inicio (reposo)
// =====================================================================

// Parte un texto en renglones que no pasen de 'ancho' pixeles, sin cortar palabras
static std::vector<std::string> partirRenglones(ofTrueTypeFont & fuente, const std::string & texto, float ancho) {
	std::vector<std::string> renglones;
	std::string actual;
	for (const std::string & palabra : ofSplitString(texto, " ")) {
		std::string prueba = actual.empty() ? palabra : actual + " " + palabra;
		if (!actual.empty() && fuente.stringWidth(prueba) > ancho) {
			renglones.push_back(actual);
			actual = palabra;
		} else {
			actual = prueba;
		}
	}
	if (!actual.empty()) renglones.push_back(actual);
	return renglones;
}

// Lo mismo, pero con los renglones parejos
static std::vector<std::string> partirParejo(ofTrueTypeFont & fuente, const std::string & texto, float anchoMax) {
	size_t cantidad = partirRenglones(fuente, texto, anchoMax).size();
	float poco = 0, mucho = anchoMax;
	for (int i = 0; i < 12; i++) {
		float medio = (poco + mucho) * 0.5f;
		if (partirRenglones(fuente, texto, medio).size() <= cantidad)
			mucho = medio;
		else
			poco = medio;
	}
	return partirRenglones(fuente, texto, mucho);
}

// Una tipografia candidata
struct Candidata {
	const char * normal;
	const char * negrita;
};

// Carga en 'fuente' la primera candidata que exista, en negrita si se pidio
static bool cargarPrimera(ofTrueTypeFont & fuente, const std::vector<Candidata> & candidatas, bool negrita, int tamano) {
	for (const Candidata & candidata : candidatas) {
		const char * ruta = candidata.normal;
		if (negrita && ofFile::doesFileExist(candidata.negrita, false)) ruta = candidata.negrita;
		if (!ofFile::doesFileExist(ruta, false)) continue;

		ofTrueTypeFontSettings config(ruta, tamano);
		config.antialiased = true;
		config.addRanges(ofAlphabet::Latin); // incluye las letras con tilde
		if (fuente.load(config)) return true;
	}
	return false;
}

// Carga las tipografias con un tamano proporcional al alto de la ventana
void ofApp::cargarFuentes() {
	const std::vector<Candidata> poema = {
		{ "C:/Windows/Fonts/candara.ttf", "C:/Windows/Fonts/candarab.ttf" },
		{ "C:/Windows/Fonts/georgia.ttf", "C:/Windows/Fonts/georgiab.ttf" },
		{ "C:/Windows/Fonts/times.ttf", "C:/Windows/Fonts/timesbd.ttf" }
	};
	const std::vector<Candidata> guia = {
		{ "C:/Windows/Fonts/consola.ttf", "C:/Windows/Fonts/consolab.ttf" },
		{ "C:/Windows/Fonts/cour.ttf", "C:/Windows/Fonts/courbd.ttf" }
	};
	int tamPoema = std::max(18, (int)(ofGetHeight() * 0.046f));
	int tamGuia = std::max(12, (int)(ofGetHeight() * 0.021f));

	fuentesListas = cargarPrimera(fuentePoema, poema, POEMA_NEGRITA, tamPoema) && cargarPrimera(fuenteGuia, guia, GUIA_NEGRITA, tamGuia);
	if (!fuentesListas) {
		ofLogError("inicio") << "No se encontraron las tipografias de Windows para la pantalla de inicio";
		return;
	}
	renglonesPoema = partirParejo(fuentePoema, TEXTO_POEMA, ofGetWidth() * 0.62f);
	renglonesGuia = partirParejo(fuenteGuia, TEXTO_GUIA, ofGetWidth() * 0.7f);
}

// El poema va centrado en la pantalla
void ofApp::dibujarInicio(float opacidad) {
	if (opacidad <= 0.001f) return;

	float centroX = ofGetWidth() * 0.5f;
	float centroY = ofGetHeight() * 0.5f;
	float latido = 0.9f + 0.1f * sinf(ofGetElapsedTimef() * 0.7f); // el poema "respira" muy despacio
	float progreso = ofClamp(segsManoAbierta / SEGS_MANO_ABIERTA, 0.0f, 1.0f);

	ofColor colorPoema(240, 228, 192, 255 * opacidad * latido);
	ofColor colorGuia(190, 182, 160);
	colorGuia.lerp(ofColor(255, 226, 150), progreso); // tira a ambar (el color de la luz) a medida
	colorGuia.a = 215 * opacidad;

	// Sin tipografia (no deberia pasar)
	if (!fuentesListas) {
		ofSetColor(colorPoema);
		ofDrawBitmapString(TEXTO_POEMA, centroX - strlen(TEXTO_POEMA) * 4.0f, centroY);
		ofSetColor(colorGuia);
		ofDrawBitmapString(TEXTO_GUIA, centroX - strlen(TEXTO_GUIA) * 4.0f, centroY + 40);
		return;
	}

	// Poema: el bloque de renglones queda centrado en la pantalla
	float altoRenglon = fuentePoema.getLineHeight();
	float altoBloque = renglonesPoema.size() * altoRenglon;
	float y = centroY - altoBloque * 0.5f + altoRenglon * 0.8f; // linea de base del primer renglon
	ofSetColor(colorPoema);
	for (const std::string & renglon : renglonesPoema) {
		fuentePoema.drawString(renglon, centroX - fuentePoema.stringWidth(renglon) * 0.5f, y);
		y += altoRenglon;
	}

	// Instruccion: debajo del poema, con un espacio en el medio
	float altoGuia = fuenteGuia.getLineHeight();
	y = centroY + altoBloque * 0.5f + altoRenglon * 0.9f + altoGuia * 0.8f;
	ofSetColor(colorGuia);
	for (const std::string & renglon : renglonesGuia) {
		fuenteGuia.drawString(renglon, centroX - fuenteGuia.stringWidth(renglon) * 0.5f, y);
		y += altoGuia;
	}
}

// Reposo u obra
void ofApp::actualizarFase(float dt) {
	bool manoAbierta = (manoVisible(0) && hands[0].open) || (manoVisible(1) && hands[1].open);

	if (enReposo) {
		// Si la mano se pierde un instante no se reinicia de golpe
		segsManoAbierta = manoAbierta ? segsManoAbierta + dt : std::max(0.0f, segsManoAbierta - 2.0f * dt);
		if (segsManoAbierta >= SEGS_MANO_ABIERTA) {
			enReposo = false;
			segsSinPresencia = 0;
		}
	} else {
		bool hayPresencia = manoVisible(0) || manoVisible(1) || silueta.hayCuerpo();
		segsSinPresencia = hayPresencia ? 0.0f : segsSinPresencia + dt;
		if (segsSinPresencia >= SEGS_REPOSO) {
			enReposo = true;
			segsManoAbierta = 0;
		}
	}

	float antes = obra;
	obra = enReposo ? std::max(0.0f, obra - dt / SEGS_SALIDA) : std::min(1.0f, obra + dt / SEGS_ENTRADA);
	if (antes > 0.0f && obra <= 0.0f) reiniciarObra(); // termino de desvanecerse
}

// Al volver al reposo la obra se congela
void ofApp::reiniciarObra() {
	silueta.cargarContornos(std::vector<ofPolyline>());
	float ahora = ofGetElapsedTimef();
	for (auto & polilla : polillas) {
		polilla->despegar();
		polilla->setSlot(-1);
		polilla->salirDeOrbita(ahora);
		if (polilla->estaComida()) polilla->revivir(ofRandom(ofGetWidth()), ofRandom(ofGetHeight())); // las comidas vuelven
	}
	for (auto * depredador : activos)
		depredador->retirar();
	activos.clear();
	repeticiones = 0; // la proxima obra empieza de cero
	segsSinDepredador = 0;
}

// =====================================================================
// Depredadores
// =====================================================================

// Cada SEGS_ENTRE_DEPREDADORES segundos de obra aparece uno de los dos
void ofApp::actualizarDepredadores(float dt) {
	if (activos.empty()) {
		if (enReposo) return; // la obra se esta apagando
		segsSinDepredador += dt;
		if (segsSinDepredador >= SEGS_ENTRE_DEPREDADORES) aparecerDepredador();
		return;
	}

	for (auto * depredador : activos) {
		depredador->actualizar(polillas, dt);
	}

	// Aparecen, se van y terminan de irse todos juntos
	Depredador * primero = activos.front();
	if (!primero->estaActivo()) {
		activos.clear(); // termino de irse
		segsSinDepredador = 0;
	} else if (!primero->estaSaliendo() && primero->segsEnPantalla() >= SEGS_DEPREDADOR) {
		for (auto * depredador : activos)
			depredador->irse();
		enviarSonidoDepredador(); // al irse vuelve a sonar su llamado
	}
}

// El buho aparece arriba y los sapos en el piso, en un lugar al azar
void ofApp::aparecerDepredador() {
	// Tipo al azar, pero nunca mas de dos veces seguidas el mismo
	bool esBuho = repeticiones >= 2 ? !ultimoFueBuho : ofRandom(1.0f) < 0.5f;
	repeticiones = (repeticiones > 0 && esBuho == ultimoFueBuho) ? repeticiones + 1 : 1;
	ultimoFueBuho = esBuho;

	float x = ofRandom(0.15f, 0.85f) * ofGetWidth();
	if (esBuho) {
		activos = { buho.get() };
		sonidoDepredador = "/buho";
		buho->aparecer(glm::vec2(x, ofGetHeight() * 0.15f));
	} else {
		// Dos sapos, uno en cada mitad de la pantalla, entre las matas de pasto
		activos = { sapos[0].get(), sapos[1].get() };
		sonidoDepredador = "/sapo";
		sapos[0]->aparecer(glm::vec2(ofRandom(0.15f, 0.45f) * ofGetWidth(), sapos[0]->alturaPiso()));
		sapos[1]->aparecer(glm::vec2(ofRandom(0.55f, 0.85f) * ofGetWidth(), sapos[1]->alturaPiso()));
	}
	enviarSonidoDepredador();
}

// Avisa a Plugdata que suene el llamado del depredador actual
void ofApp::enviarSonidoDepredador() {
	ofxOscMessage mensaje;
	mensaje.setAddress(sonidoDepredador);
	mensaje.addIntArg(1);
	sender.sendMessage(mensaje, false);
}

// Cuanto alumbran las lamparas un punto, de 0 a 1
float ofApp::iluminacion(glm::vec2 punto) const {
	float mejor = 0.0f;
	for (int i = 0; i < 2; i++) {
		float cerca = 1.0f - ofClamp(glm::distance(punto, glm::vec2(lamparaPos[i].x, lamparaPos[i].y)) / (radioHalo[i] * 1.3f), 0.0f, 1.0f);
		mejor = std::max(mejor, luz[i] * cerca);
	}
	return mejor;
}

void ofApp::draw() {
	// Fondo azul noche
	ofBackground(ofLerp(4, 14, brillo), ofLerp(5, 16, brillo), ofLerp(12, 38, brillo));

	// Paisaje (los sapos van entre el pasto)
	paisaje.dibujarFondo();
	for (auto * depredador : activos)
		if (depredador != buho.get()) depredador->dibujar(iluminacion(depredador->getPosition()), obra);
	paisaje.dibujarPastoFrente();

	// Pantalla de inicio
	dibujarInicio(1.0f - obra * obra * (3.0f - 2.0f * obra));

	// El buho (los sapos ya se dibujaron entre el pasto)
	for (auto * depredador : activos)
		if (depredador == buho.get()) depredador->dibujar(iluminacion(depredador->getPosition()), obra);

	// Halos y despues focos
	for (int i = 0; i < 2; i++)
		dibujarHalo(i);
	for (int i = 0; i < 2; i++)
		dibujarLampara(i);

	// Las polillas van adelante de todo
	if (obra > 0.0f) {
		for (auto & polilla : polillas)
			polilla->dibujarEstela(brillo, obra);
		for (auto & polilla : polillas)
			polilla->dibujar(brillo, obra);
	}
	ofSetColor(255);

	// Si no encontre el tracker, aviso arriba a la izquierda
	if (trackerMissing) {
		ofDrawBitmapStringHighlight("Falta instalar el tracker: ejecuta bin/data/tracker/setup_tracker.bat", 10, 20, ofColor(190, 0, 0), ofColor::white);
	}

	if (showDebug) dibujarVistaCamara();
	if (showProfundidad) dibujarVistaProfundidad();
}

// Profundidad de la Kinect a colores
void ofApp::actualizarProfundidad() {
	const ofFloatPixels & dist = kinect.getDistancePixels(); // milimetros, 0 = sin dato
	if (!dist.isAllocated()) return;
	int w = (int)dist.getWidth(), h = (int)dist.getHeight();
	if (profPix.getWidth() != w || profPix.getHeight() != h) profPix.allocate(w, h, OF_PIXELS_RGB);

	const float * src = dist.getData();
	unsigned char * dst = profPix.getData();
	for (int i = 0, n = w * h; i < n; i++, dst += 3) {
		float mm = src[i];
		if (mm <= 0.0f) {
			dst[0] = dst[1] = dst[2] = 0;
			continue;
		}
		float brillo = ofMap(mm, 4000.0f, 500.0f, 25.0f, 255.0f, true);
		bool enBanda = mm >= Silueta::PROFUNDIDAD_MIN_MM && mm <= Silueta::PROFUNDIDAD_MAX_MM;
		dst[0] = (unsigned char)(enBanda ? brillo * 0.35f : brillo);
		dst[1] = (unsigned char)(enBanda ? brillo * 0.65f : brillo);
		dst[2] = (unsigned char)brillo;
	}
	profTex.loadData(profPix);
}

// Vista de la profundidad
void ofApp::dibujarVistaProfundidad() {
	float pw = 320, ph = 240;
	float px = showDebug ? 10 + pw + 10 : 10, py = ofGetHeight() - ph - 10;
	ofSetColor(255);
	if (profTex.isAllocated()) profTex.draw(px + pw, py, -pw, ph); // ancho negativo = imagen dada vuelta
	ofNoFill();
	ofSetColor(120);
	ofDrawRectangle(px, py, pw, ph);
	for (int i = 0; i < 2; i++) {
		if (!manoVisible(i)) continue;
		ofSetColor(hands[i].open ? ofColor(80, 255, 120) : ofColor(255, 80, 80));
		ofDrawCircle(px + hands[i].palm.x * pw, py + hands[i].palm.y * ph, 12);
	}
	ofFill();
	ofSetColor(255);
	if (showTextos) ofDrawBitmapStringHighlight("Profundidad (tecla B para ocultar)  claro = cerca, azul = banda de la silueta " + ofToString(Silueta::PROFUNDIDAD_MIN_MM, 0) + "-" + ofToString(Silueta::PROFUNDIDAD_MAX_MM, 0) + " mm", px, py - 8);
}

// Vista de la camara IR
void ofApp::dibujarVistaCamara() {
	float pw = 320, ph = 240;
	float px = 10, py = ofGetHeight() - ph - 10;
	ofSetColor(255);
	if (irTex.isAllocated()) irTex.draw(px + pw, py, -pw, ph); // ancho negativo = imagen dada vuelta
	ofNoFill();
	ofSetColor(120);
	ofDrawRectangle(px, py, pw, ph);
	silueta.dibujarDebug(px, py, pw, ph, showTextos); // contorno de la silueta y datos de quietud
	for (int i = 0; i < 2; i++) {
		if (!manoVisible(i)) continue;
		float x = px + hands[i].palm.x * pw;
		float y = py + hands[i].palm.y * ph;
		ofSetColor(hands[i].open ? ofColor(80, 255, 120) : ofColor(255, 80, 80));
		ofDrawCircle(x, y, 12);
		if (showTextos && hands[i].distValid) ofDrawBitmapString(ofToString(hands[i].distMM, 0) + " mm", x + 16, y + 4);
	}
	ofFill();
	ofSetColor(255);
	if (showTextos) ofDrawBitmapStringHighlight("Camara IR (tecla V para ocultar)", px, py - 8);
}

// Halo de la lampara
void ofApp::dibujarHalo(int i) {
	if (luz[i] < 0.01f) return; // apagada: no hay halo

	// Un parpadeo leve con ruido, como un foco viejo
	float parpadeo = ofNoise(ofGetElapsedTimef() * 3.0f, i * 10.0f);
	float radioMax = radioHalo[i] * (0.95f + 0.1f * parpadeo);

	ofEnableBlendMode(OF_BLENDMODE_ADD);
	int anillos = 10;
	for (int k = 0; k < anillos; k++) {
		float radio = radioMax * (1 - k / (float)anillos);
		ofSetColor(255, 190, 90, 8 * luz[i]);
		ofDrawCircle(lamparaPos[i].x, lamparaPos[i].y, radio);
	}
	ofEnableBlendMode(OF_BLENDMODE_ALPHA); // vuelvo a la mezcla normal
}

// Foco de la lampara
void ofApp::dibujarLampara(int i) {
	if (luz[i] < 0.01f) return; // apagada: no se dibuja nada

	// Color segun el brillo
	ofSetColor(ofLerp(70, 255, luz[i]), ofLerp(62, 225, luz[i]), ofLerp(55, 150, luz[i]), 255 * ofClamp(luz[i] * 2.0f, 0.0f, 1.0f));
	ofDrawCircle(lamparaPos[i].x, lamparaPos[i].y, RADIO_FOCO);

	// Centro mas claro, que solo se nota cuando esta prendida
	ofSetColor(255, 250, 230, 255 * luz[i]);
	ofDrawCircle(lamparaPos[i].x, lamparaPos[i].y, RADIO_FOCO * 0.5f);
	ofSetColor(255);
}

// =====================================================================
// Teclado y cierre
// =====================================================================

void ofApp::keyPressed(int key) {
	// Flechas: inclino la Kinect hacia arriba o abajo, de a 5 grados
	if (key == OF_KEY_UP) {
		angle = ofClamp(angle + 5, -30, 30);
		kinect.setCameraTiltAngle(angle);
	}
	if (key == OF_KEY_DOWN) {
		angle = ofClamp(angle - 5, -30, 30);
		kinect.setCameraTiltAngle(angle);
	}

	if (key == 'v' || key == 'V') showDebug = !showDebug; // vista de la camara IR
	if (key == 'b' || key == 'B') showProfundidad = !showProfundidad; // vista de la profundidad
	if (key == 't' || key == 'T') showTextos = !showTextos; // textos y numeros de las vistas
	if (key == 'r' || key == 'R') restartTracker(); // reinicio el reconocimiento de manos
	if (key == 's' || key == 'S') silueta.alternarFuente(); // silueta: MediaPipe <-> profundidad de la Kinect

	// F: alterno entre fullscreen sin bordes y ventana maximizada con bordes
	if (key == 'f' || key == 'F') {
		pantallaCompleta = !pantallaCompleta;
		ofSetFullscreen(pantallaCompleta);
		if (pantallaCompleta) {
			ofHideCursor(); // en fullscreen tampoco quiero ver el mouse
		} else {
			ofShowCursor();
			maximizarEn = 3; // update() maximiza la ventana en unos cuadros
		}
	}
}

// Si cambia el tamano de la ventana
void ofApp::windowResized(int w, int h) {
	box2d.createBounds(0, 0, w, h);
	for (auto & sapo : sapos) // el piso de los sapos sigue el alto de la ventana
		if (sapo) sapo->crearPiso(box2d);
	paisaje.setup(w, h); // rehago el campo para el nuevo tamano
	cargarFuentes(); // y los textos del inicio
}

// Al cerrar: dejo la Kinect derecha, la apago y cierro la conexion
void ofApp::exit() {
	kinect.setCameraTiltAngle(0);
	kinect.close();
	server.close();
}
