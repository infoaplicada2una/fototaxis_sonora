#include "Paisaje.h"
#include <random>

// =====================================================================
// PARA AJUSTAR EL PAISAJE
static const float VISIBILIDAD = 1.0f; // multiplica la transparencia de todo
static const float VIENTO = 1.0f; // cuanto se mueven el pasto y los arboles
static const float LUZ_LAMPARA = 1.0f; // cuanto ilumina la lampara lo que tiene cerca
static const int ACTUALIZAR_CADA = 2; // rearmar las mallas cada tantos cuadros
static const unsigned SEMILLA = 7; // semilla del generador aleatorio

// Que tan oscuro es el paisaje
static const float OSCURECER = 0.60f;
static const float OSCURECER_BRUMA = 0.85f; // la bruma se oscurece menos para que no desaparezca

// Arboles: pixeles de ancho por arbol
static const float PX_POR_ARBOL[2] = { 46.0f, 88.0f }; // [0] lejanos, [1] medios
static const float PROB_HUECO_ARBOL = 0.12f; // probabilidad de dejar un hueco

// Estrellas: motas de luz muy suaves que titilan despacio
static const float PX2_POR_ESTRELLA = 20000.0f; // pixeles cuadrados de cielo por estrella
static const float BRILLO_ESTRELLAS = 1.5f; // 0 = no se ven, 1 = muy sutil

// Luciernagas: puntitos de luz que flotan cerca del pasto
static const float PX_POR_LUCIERNAGA = 46.0f; // pixeles de ancho por luciernaga
static const float BRILLO_LUCIERNAGAS = 1.0f; // 0 = no se ven

// Colores de cada capa
static const float TINTA_BRUMA[4] = { 60, 82, 128, 15 };
static const float TINTA_COLINA[2][4] = { { 10, 17, 34, 80 }, { 9, 22, 32, 95 } };
static const float TINTA_ARBOL[2][4] = { { 13, 22, 42, 62 }, { 10, 26, 38, 80 } };
static const float TINTA_PASTO[3][4] = { { 9, 27, 33, 85 }, { 10, 33, 36, 105 }, { 12, 38, 40, 130 } };

// Cuanto ocupa cada capa
static const float BRUMA_Y[3] = { 0.50f, 0.66f, 0.83f }; // altura del centro de cada banda de bruma
static const float BRUMA_GROSOR[3] = { 0.16f, 0.18f, 0.14f };

// =====================================================================
// Armado
// =====================================================================

void Paisaje::setup(float anchoVentana, float altoVentana) {
	ancho = anchoVentana;
	alto = altoVentana;
	construirColinas();
	construirArboles();
	construirPasto();
	construirEstrellas();
	construirLuciernagas();
}

void Paisaje::construirColinas() {
	// base: a que altura corre el borde
	colinas[0] = { alto * 0.60f, alto * 0.07f, 0.0016f, 3.0f };
	colinas[1] = { alto * 0.70f, alto * 0.06f, 0.0022f, 41.0f };
}

float Paisaje::cresta(int colina, float x) const {
	const Colina & c = colinas[colina];
	// dos capas de ruido
	float n = ofNoise(x * c.frecuencia + c.desfase) * 0.75f + ofNoise(x * c.frecuencia * 3.1f + c.desfase * 2.0f) * 0.25f;
	return c.base + (n - 0.5f) * 2.0f * c.amplitud;
}

void Paisaje::construirArboles() {
	std::mt19937 rng(SEMILLA + 1);
	auto azar = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

	const int cantidad[2] = { (int)(ancho / PX_POR_ARBOL[0]), (int)(ancho / PX_POR_ARBOL[1]) }; // lejanos: muchos y chicos
	const float altoMin[2] = { 0.14f, 0.22f };
	const float altoMax[2] = { 0.26f, 0.40f };

	for (int capa = 0; capa < 2; capa++) {
		arboles[capa].clear();
		for (int i = 0; i < cantidad[capa]; i++) {
			if (azar(0, 1) < PROB_HUECO_ARBOL) continue; // algunos huecos para que no sea una pared pareja
			Arbol a;
			a.x = (i + 0.5f) / cantidad[capa] * ancho + azar(-0.4f, 0.4f) * ancho / cantidad[capa];
			a.alto = alto * azar(altoMin[capa], altoMax[capa]);
			a.base = cresta(capa, a.x) + alto * 0.012f; // parado sobre su colina
			a.ancho = a.alto * azar(0.16f, 0.30f);
			float sorteo = azar(0, 1);
			a.tipo = sorteo < 0.45f ? 0 : (sorteo < 0.80f ? 1 : 2);
			a.pisos = (int)azar(4, 7);
			a.fase = azar(0, 100);
			a.tono = azar(0.75f, 1.0f);
			arboles[capa].push_back(a);
		}
	}
}

void Paisaje::construirPasto() {
	std::mt19937 rng(SEMILLA + 2);
	auto azar = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

	const float densidad[3] = { 0.42f, 0.36f, 0.40f }; // hojas por pixel de ancho
	const float baseMin[3] = { 0.74f, 0.84f, 0.95f }; // donde nacen las hojas
	const float baseMax[3] = { 0.80f, 0.90f, 1.02f };
	const float altoMin[3] = { 0.04f, 0.07f, 0.11f }; // largo de las hojas
	const float altoMax[3] = { 0.09f, 0.14f, 0.22f };
	const float anchoMin[3] = { 0.0045f, 0.0060f, 0.0090f }; // medio ancho de la base
	const float anchoMax[3] = { 0.0075f, 0.0100f, 0.0150f };

	for (int capa = 0; capa < 3; capa++) {
		pasto[capa].clear();
		int n = (int)(ancho * densidad[capa]);
		for (int i = 0; i < n; i++) {
			Hoja h;
			h.x = azar(-10, ancho + 10);
			h.base = alto * azar(baseMin[capa], baseMax[capa]);
			h.alto = alto * azar(altoMin[capa], altoMax[capa]);
			h.ancho = alto * azar(anchoMin[capa], anchoMax[capa]);
			h.curva = azar(-0.25f, 0.25f); // hacia que lado se inclina de nacimiento
			pasto[capa].push_back(h);
		}
	}
}

// Estrellas
void Paisaje::construirEstrellas() {
	std::mt19937 rng(SEMILLA + 3);
	auto azar = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

	estrellas.clear();
	int n = (int)(ancho * alto / PX2_POR_ESTRELLA);
	for (int i = 0; i < n; i++) {
		Estrella e;
		e.x = azar(0, ancho);
		float limite = cresta(0, e.x) - alto * 0.04f; // no se meten detras de las colinas
		e.y = limite * powf(azar(0, 1), 1.25f); // un poco mas juntas hacia arriba
		float sorteo = azar(0, 1);
		e.radio = sorteo < 0.75f ? azar(1.0f, 1.7f) : azar(1.9f, 2.9f); // casi todas muy chicas
		e.fase = azar(0, 1000);
		e.vel = azar(0.10f, 0.32f); // titilan muy despacio
		e.brillo = azar(0.6f, 1.0f);
		e.calido = azar(0, 1) < 0.18f ? 1.0f : 0.0f;
		estrellas.push_back(e);
	}
}

// Luciernagas
void Paisaje::construirLuciernagas() {
	std::mt19937 rng(SEMILLA + 4);
	auto azar = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

	luciernagas.clear();
	int n = (int)(ancho / PX_POR_LUCIERNAGA);
	for (int i = 0; i < n; i++) {
		Luciernaga l;
		l.x = azar(0, ancho);
		l.y = alto * azar(0.74f, 0.96f); // a la altura del pasto
		l.radioX = azar(50.0f, 130.0f);
		l.radioY = azar(18.0f, 48.0f);
		l.vel = azar(0.10f, 0.22f); // que tan rapido deambula
		l.fase = azar(0, 1000);
		l.velParpadeo = azar(1.4f, 2.6f); // un pulso cada 2 a 4 segundos
		l.tam = azar(0.8f, 1.4f);
		l.delante = azar(0, 1) < 0.35f;
		luciernagas.push_back(l);
	}
}

// =====================================================================
// Cada cuadro
// =====================================================================

void Paisaje::update(float t, float b, const ofVec2f lamparaPos[2], const float luz[2], const float radioHalo[2]) {
	tiempo = t;
	brillo = b;
	for (int i = 0; i < 2; i++) {
		lampX[i] = lamparaPos[i].x;
		lampY[i] = lamparaPos[i].y;
		lampLuz[i] = luz[i];
		lampRadio[i] = radioHalo[i];
	}

	// Armar las mallas (miles de vertices con su color) es lo mas pesado
	if (cuadro++ % ACTUALIZAR_CADA != 0) return;
	for (int i = 0; i < 3; i++)
		armarBruma(i);
	for (int i = 0; i < 2; i++)
		armarColina(i);
	for (int i = 0; i < 2; i++)
		armarArboles(i);
	for (int i = 0; i < 3; i++)
		armarPasto(i);
	armarEstrellas();
	armarLuciernagas();
}

void Paisaje::dibujarFondo() {
	ofEnableAlphaBlending();
	ofSetColor(255);

	// las estrellas van primero
	ofEnableBlendMode(OF_BLENDMODE_ADD);
	mEstrellas.draw();
	ofEnableBlendMode(OF_BLENDMODE_ALPHA);

	mBruma[0].draw();
	mColina[0].draw();
	mArbol[0].draw();
	mBruma[1].draw();
	mColina[1].draw();
	mArbol[1].draw();
	mPasto[0].draw();

	// luciernagas que pasan por detras del pasto de frente
	ofEnableBlendMode(OF_BLENDMODE_ADD);
	mLuciernaga[0].draw();
	ofEnableBlendMode(OF_BLENDMODE_ALPHA);

	mBruma[2].draw();
	mPasto[1].draw();
}

void Paisaje::dibujarPastoFrente() {
	ofEnableAlphaBlending();
	ofSetColor(255);
	mPasto[2].draw();

	// y las luciernagas que pasan por delante
	ofEnableBlendMode(OF_BLENDMODE_ADD);
	mLuciernaga[1].draw();
	ofEnableBlendMode(OF_BLENDMODE_ALPHA);
}

// Color de un punto de una capa
ofFloatColor Paisaje::colorEn(const Tinta & t, float multiplicadorAlpha, float x, float y, float oscurecer) const {
	if (oscurecer < 0) oscurecer = OSCURECER;
	float lum = (1.0f + 0.45f * brillo) * oscurecer; // oscurecer baja todo el paisaje
	float r = t.r * lum, g = t.g * lum, b = t.b * lum;
	float a = t.a * (0.85f + 0.35f * brillo) * VISIBILIDAD * multiplicadorAlpha;

	float w = 0;
	for (int i = 0; i < 2; i++) {
		if (lampLuz[i] < 0.01f) continue;
		float dx = x - lampX[i], dy = y - lampY[i];
		float sigma = lampRadio[i] * 0.8f;
		w += lampLuz[i] * exp(-(dx * dx + dy * dy) / (2.0f * sigma * sigma));
	}
	w = std::min(1.0f, w) * LUZ_LAMPARA;
	r += (255 - r) * 0.30f * w; // hacia el ambar de la lampara
	g += (190 - g) * 0.30f * w;
	b += (90 - b) * 0.30f * w;
	a *= 1.0f + 1.6f * w;

	return ofFloatColor(ofClamp(r / 255.0f, 0, 1), ofClamp(g / 255.0f, 0, 1), ofClamp(b / 255.0f, 0, 1), ofClamp(a / 255.0f, 0, 1));
}

void Paisaje::triangulo(ofMesh & m, glm::vec3 a, ofFloatColor ca, glm::vec3 b, ofFloatColor cb, glm::vec3 c, ofFloatColor cc) {
	m.addVertex(a);
	m.addColor(ca);
	m.addVertex(b);
	m.addColor(cb);
	m.addVertex(c);
	m.addColor(cc);
}

// Bruma
void Paisaje::armarBruma(int i) {
	ofMesh & m = mBruma[i];
	m.clear();
	m.setMode(OF_PRIMITIVE_TRIANGLES);
	m.enableColors(); // cada vertice trae su propio color y transparencia

	Tinta tinta = { TINTA_BRUMA[0], TINTA_BRUMA[1], TINTA_BRUMA[2], TINTA_BRUMA[3] };
	float yc = alto * BRUMA_Y[i], mitad = alto * BRUMA_GROSOR[i] * 0.5f;
	const int columnas = 32;
	for (int c = 0; c < columnas; c++) {
		float x0 = c * ancho / columnas, x1 = (c + 1) * ancho / columnas;
		float n0 = ofLerp(0.25f, 1.0f, ofNoise(x0 * 0.0018f + tiempo * 0.04f + i * 11.0f));
		float n1 = ofLerp(0.25f, 1.0f, ofNoise(x1 * 0.0018f + tiempo * 0.04f + i * 11.0f));
		ofFloatColor medio0 = colorEn(tinta, n0, x0, yc, OSCURECER_BRUMA), medio1 = colorEn(tinta, n1, x1, yc, OSCURECER_BRUMA);
		ofFloatColor borde0 = medio0, borde1 = medio1;
		borde0.a = 0;
		borde1.a = 0;
		glm::vec3 a0(x0, yc - mitad, 0), a1(x1, yc - mitad, 0), b0(x0, yc, 0), b1(x1, yc, 0), c0(x0, yc + mitad, 0), c1(x1, yc + mitad, 0);
		triangulo(m, a0, borde0, a1, borde1, b0, medio0);
		triangulo(m, a1, borde1, b1, medio1, b0, medio0);
		triangulo(m, b0, medio0, b1, medio1, c0, borde0);
		triangulo(m, b1, medio1, c1, borde1, c0, borde0);
	}
}

// Colinas
void Paisaje::armarColina(int i) {
	ofMesh & m = mColina[i];
	m.clear();
	m.setMode(OF_PRIMITIVE_TRIANGLES);
	m.enableColors(); // cada vertice trae su propio color y transparencia

	Tinta tinta = { TINTA_COLINA[i][0], TINTA_COLINA[i][1], TINTA_COLINA[i][2], TINTA_COLINA[i][3] };
	const float paso = 14;
	for (float x = 0; x < ancho; x += paso) {
		float x1 = std::min(x + paso, ancho);
		float y0 = cresta(i, x), y1 = cresta(i, x1);
		ofFloatColor arriba0 = colorEn(tinta, 1.0f, x, y0), arriba1 = colorEn(tinta, 1.0f, x1, y1);
		ofFloatColor abajo0 = colorEn(tinta, 0.25f, x, alto), abajo1 = colorEn(tinta, 0.25f, x1, alto);
		glm::vec3 a(x, y0, 0), b(x1, y1, 0), c(x, alto, 0), d(x1, alto, 0);
		triangulo(m, a, arriba0, b, arriba1, c, abajo0);
		triangulo(m, b, arriba1, d, abajo1, c, abajo0);
	}
}

// Arboles
void Paisaje::armarArboles(int capa) {
	ofMesh & m = mArbol[capa];
	m.clear();
	m.setMode(OF_PRIMITIVE_TRIANGLES);
	m.enableColors(); // cada vertice trae su propio color y transparencia

	Tinta tinta = { TINTA_ARBOL[capa][0], TINTA_ARBOL[capa][1], TINTA_ARBOL[capa][2], TINTA_ARBOL[capa][3] };

	for (const Arbol & a : arboles[capa]) {
		float x = a.x;
		// el viento mueve mas la parte de arriba que la de abajo
		auto desvio = [&](float y) {
			float altura = ofClamp((a.base - y) / a.alto, 0, 1);
			float soplo = (ofNoise(tiempo * 0.25f + a.fase) - 0.5f) * 2.0f;
			return soplo * a.alto * 0.035f * VIENTO * powf(altura, 1.6f);
		};
		auto col = [&](float mult, float y) { return colorEn(tinta, mult * a.tono, x, y); };

		float topeTronco = a.base - a.alto * 0.20f;

		// tronco: un rectangulo finito
		{
			float semi = a.ancho * 0.05f;
			ofFloatColor cb = col(0.9f, a.base), ca = col(0.9f, topeTronco);
			glm::vec3 p0(x - semi, a.base, 0), p1(x + semi, a.base, 0), p2(x - semi + desvio(topeTronco), topeTronco, 0), p3(x + semi + desvio(topeTronco), topeTronco, 0);
			triangulo(m, p0, cb, p1, cb, p2, ca);
			triangulo(m, p1, cb, p3, ca, p2, ca);
		}

		float copa = a.alto * 0.80f;

		if (a.tipo == 0) {
			// pinos: triangulos apilados, cada uno un poco mas angosto que el de abajo
			for (int p = 0; p < a.pisos; p++) {
				float f0 = p / (float)a.pisos, f1 = (p + 1) / (float)a.pisos;
				float yBase = topeTronco - copa * f0 * 0.80f;
				float yPunta = topeTronco - copa * std::min(1.0f, f1 + 0.20f);
				float semi = a.ancho * 0.5f * (1.0f - f0 * 0.78f);
				glm::vec3 pi(x - semi + desvio(yBase), yBase, 0), pd(x + semi + desvio(yBase), yBase, 0), pp(x + desvio(yPunta), yPunta, 0);
				ofFloatColor cBase = col(1.0f, yBase), cPunta = col(0.7f, yPunta);
				triangulo(m, pi, cBase, pd, cBase, pp, cPunta);
			}
		} else if (a.tipo == 1) {
			// copa redonda: tres circulos que se superponen
			const float cx[3] = { 0.0f, -0.42f, 0.42f };
			const float cy[3] = { 0.0f, 0.22f, 0.20f };
			const float rr[3] = { 0.50f, 0.38f, 0.40f };
			float centroY = topeTronco - copa * 0.45f;
			for (int k = 0; k < 3; k++) {
				float r0 = a.ancho * rr[k];
				float px = x + cx[k] * a.ancho * 0.9f, py = centroY + cy[k] * a.ancho;
				const int lados = 14;
				ofFloatColor cc = col(1.0f, py), ce = col(0.55f, py);
				for (int s = 0; s < lados; s++) {
					float a0 = TWO_PI * s / lados, a1 = TWO_PI * (s + 1) / lados;
					glm::vec3 centro(px + desvio(py), py, 0);
					glm::vec3 e0(px + cos(a0) * r0 + desvio(py + sin(a0) * r0), py + sin(a0) * r0, 0);
					glm::vec3 e1(px + cos(a1) * r0 + desvio(py + sin(a1) * r0), py + sin(a1) * r0, 0);
					triangulo(m, centro, cc, e0, ce, e1, ce);
				}
			}
		} else {
			// cipres: una hoja larga y angosta, mas ancha en el medio
			const int tramos = 8;
			float yAbajo = topeTronco + a.alto * 0.04f;
			float yArriba = a.base - a.alto;
			for (int s = 0; s < tramos; s++) {
				float u0 = s / (float)tramos, u1 = (s + 1) / (float)tramos;
				float y0 = ofLerp(yAbajo, yArriba, u0), y1 = ofLerp(yAbajo, yArriba, u1);
				float w0 = a.ancho * 0.32f * powf(std::max(0.0f, sinf(PI * u0)), 0.75f), w1 = a.ancho * 0.32f * powf(std::max(0.0f, sinf(PI * u1)), 0.75f);
				ofFloatColor c0 = col(1.0f - 0.3f * u0, y0), c1 = col(1.0f - 0.3f * u1, y1);
				glm::vec3 l0(x - w0 + desvio(y0), y0, 0), r0(x + w0 + desvio(y0), y0, 0), l1(x - w1 + desvio(y1), y1, 0), r1(x + w1 + desvio(y1), y1, 0);
				triangulo(m, l0, c0, r0, c0, l1, c1);
				triangulo(m, r0, c0, r1, c1, l1, c1);
			}
		}
	}
}

// Pasto
void Paisaje::armarPasto(int capa) {
	ofMesh & m = mPasto[capa];
	m.clear();
	m.setMode(OF_PRIMITIVE_TRIANGLES);
	m.enableColors(); // cada vertice trae su propio color y transparencia

	Tinta tinta = { TINTA_PASTO[capa][0], TINTA_PASTO[capa][1], TINTA_PASTO[capa][2], TINTA_PASTO[capa][3] };

	for (const Hoja & h : pasto[capa]) {
		// viento: ruido que cambia de a poco + una racha lenta que recorre todo el campo
		float ruido = ofNoise(h.x * 0.004f, tiempo * 0.35f * VIENTO + capa * 7.3f);
		float racha = sinf(tiempo * 0.23f + h.x * 0.0021f + capa) * 0.5f;
		float empuje = ((ruido - 0.5f) * 2.0f * 0.20f + racha * 0.12f) * h.alto * VIENTO;

		float puntaX = h.x + h.curva * h.alto + empuje;
		float medioX = h.x + (puntaX - h.x) * 0.35f;
		float yMedio = h.base - h.alto * 0.55f, yPunta = h.base - h.alto;

		ofFloatColor cBase = colorEn(tinta, 0.55f, h.x, h.base - h.alto * 0.5f);
		ofFloatColor cMedio = colorEn(tinta, 0.85f, h.x, h.base - h.alto * 0.5f);
		ofFloatColor cPunta = colorEn(tinta, 1.0f, h.x, h.base - h.alto * 0.5f);

		glm::vec3 bI(h.x - h.ancho, h.base, 0), bD(h.x + h.ancho, h.base, 0);
		glm::vec3 mI(medioX - h.ancho * 0.6f, yMedio, 0), mD(medioX + h.ancho * 0.6f, yMedio, 0);
		glm::vec3 punta(puntaX, yPunta, 0);
		triangulo(m, bI, cBase, bD, cBase, mI, cMedio);
		triangulo(m, bD, cBase, mD, cMedio, mI, cMedio);
		triangulo(m, mI, cMedio, mD, cMedio, punta, cPunta);
	}
}

// Disco suave hecho con un abanico de triangulos
void Paisaje::disco(ofMesh & m, float x, float y, float radio, ofFloatColor centro, ofFloatColor borde, int lados) {
	for (int s = 0; s < lados; s++) {
		float a0 = TWO_PI * s / lados, a1 = TWO_PI * (s + 1) / lados;
		triangulo(m, glm::vec3(x, y, 0), centro, glm::vec3(x + cos(a0) * radio, y + sin(a0) * radio, 0), borde, glm::vec3(x + cos(a1) * radio, y + sin(a1) * radio, 0), borde);
	}
}

// Estrellas
void Paisaje::armarEstrellas() {
	ofMesh & m = mEstrellas;
	m.clear();
	m.setMode(OF_PRIMITIVE_TRIANGLES);
	m.enableColors();

	float apagado = 1.0f - 0.25f * brillo; // con las manos abiertas el cielo se aclara
	for (const Estrella & e : estrellas) {
		float n = ofNoise(e.fase, tiempo * e.vel);
		float titilar = ofClamp(ofMap(n, 0.25f, 0.75f, 0.35f, 1.0f), 0.35f, 1.0f);
		float a = titilar * e.brillo * apagado * BRILLO_ESTRELLAS;

		// blanco azulado, y algunas apenas crema
		float r = ofLerp(165, 225, e.calido), g = ofLerp(185, 205, e.calido), b = ofLerp(235, 165, e.calido);
		ofFloatColor nucleo(r / 255.0f, g / 255.0f, b / 255.0f, ofClamp(0.70f * a, 0, 1));
		ofFloatColor halo(r / 255.0f, g / 255.0f, b / 255.0f, ofClamp(0.14f * a, 0, 1));
		ofFloatColor nada = nucleo;
		nada.a = 0;

		disco(m, e.x, e.y, e.radio * 4.0f, halo, nada, 8); // resplandor
		disco(m, e.x, e.y, e.radio, nucleo, nada, 6); // nucleo
	}
}

// Luciernagas
void Paisaje::armarLuciernagas() {
	for (int k = 0; k < 2; k++) {
		mLuciernaga[k].clear();
		mLuciernaga[k].setMode(OF_PRIMITIVE_TRIANGLES);
		mLuciernaga[k].enableColors();
	}

	float apagado = 1.0f - 0.35f * brillo; // con luz de fondo se notan menos
	for (const Luciernaga & l : luciernagas) {
		float px = l.x + (ofNoise(l.fase, tiempo * l.vel) - 0.5f) * 2.0f * l.radioX;
		float py = l.y + (ofNoise(l.fase + 50.0f, tiempo * l.vel * 1.3f) - 0.5f) * 2.0f * l.radioY;
		px = ofClamp(px, 0, ancho);

		// pulso: s^4 deja la luz apagada la mayor parte del tiempo y la prende de a ratos
		float s = 0.5f + 0.5f * sinf(tiempo * l.velParpadeo + l.fase);
		float pulso = 0.06f + 0.94f * powf(s, 4.0f);
		float a = pulso * apagado * BRILLO_LUCIERNAGAS * (l.delante ? 1.0f : 0.75f);

		ofFloatColor nucleo(0.92f, 0.98f, 0.72f, ofClamp(0.85f * a, 0, 1));
		ofFloatColor glow(0.72f, 0.92f, 0.47f, ofClamp(0.13f * a, 0, 1));
		ofFloatColor nada = glow;
		nada.a = 0;

		ofMesh & m = mLuciernaga[l.delante ? 1 : 0];
		disco(m, px, py, l.tam * 9.0f, glow, nada, 8); // resplandor
		disco(m, px, py, l.tam * 1.7f, nucleo, nada, 6); // el puntito
	}
}
