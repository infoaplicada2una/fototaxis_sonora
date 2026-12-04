#include "Silueta.h"
#include <algorithm>

// =====================================================================
// PARAMETROS (todo lo ajustable de la silueta esta en este archivo)
// =====================================================================

// --- Fuente de profundidad
static const float AREA_MIN = 0.01f; // area minima de una persona
static const int MAX_CUERPOS = 3; // cuantas personas como maximo
static const int PROCESAR_CADA = 1; // procesa 1 de cada tantos cuadros de profundidad
static const float SEGS_SIN_DATOS = 1.0f; // sin datos, se borra la silueta

// --- Forma del contorno
static const float TOLERANCIA_PX = 3.0f; // simplifica el contorno
static const int PUNTOS_BORDE = 400; // lugares para posarse

// Una persona que sale de la imagen de la camara sigue existiendo afuera
static const float BORDE_PANTALLA_PX = 14.0f; // punto pegado al borde de la imagen
static const float EXTENSION_PX = 80.0f; // cuanto se lo estira hacia afuera de la pantalla
static const float MARGEN_POSADA_PX = 40.0f; // no se posan a menos de esto del borde de la pantalla

// --- Quietud
static const float SEGS_QUIETO = 3.0f; // cuanto tiene que estar quieta
static const float SEGS_RAMPA = 6.0f; // desde ahi, en cuanto tiempo se van sumando todas
static const float PERIODO_REFERENCIA = 0.5f;
static const float TOL_MOVIMIENTO = 0.04f; // un punto "se movio" si se corrio mas que esto
static const float UMBRAL_MOVIMIENTO = 0.15f; // umbral para pasar a moviendose
static const float UMBRAL_QUIETO = 0.07f; // umbral para volver a quieta
static const float SUAVIZADO_MOVIMIENTO = 0.5f; // 0 a 1 por comparacion

// --- Agitacion -> velocidad de las polillas
static const float ENERGIA_CALMA = 0.02f;
static const float ENERGIA_FRENETICA = 0.16f;
static const float FACTOR_CALMA = 0.65f; // velocidad de vuelo con la persona en calma
static const float FACTOR_FRENETICA = 3.2f; // velocidad de vuelo con la persona muy agitada
static const float SEGS_CAMBIO_VELOCIDAD = 1.0f; // cuanto tardan las polillas en acomodar su velocidad

// --- Choque, repulsion y salida
static const float ALCANCE_REPULSION = 70.0f; // alcance de la repulsion
static const float ACEL_REPULSION = 15.0f; // repulsion pegada al borde
static const float REPULSION_APAGA_DESDE = 0.5f; // la repulsion empieza a apagarse al quedarse quieta
static const float REPULSION_APAGA_EN = 1.5f; // apagado total
static const float TIEMPO_SALIDA = 0.12f; // tiempo de salida
static const float VEL_SALIDA_MAX = 15.0f; // velocidad maxima de salida
static const float ACEL_SALIDA = 35.0f; // empuje con el que termina de apartarse
static const float MARGEN_SALIDA_PX = 3.0f; // margen para volver a chocar

// --- Posarse
static const int SEPARACION_SLOTS = 3; // lugares vecinos que deja libres una polilla posada
static const float DISTANCIA_ATERRIZAJE_PX = 6.0f; // distancia de aterrizaje
static const float CONTACTO_PX = 4.0f; // margen de contacto con el borde
static const float DISTANCIA_CONTACTO_PX = 60.0f; // distancia maxima al lugar
static const float DISTANCIA_DESPEGUE_PX = 35.0f; // distancia de despegue
static const float MAX_SEGS_HACIA_LUGAR = 12.0f; // tiempo maximo hacia su lugar
static const float SEGS_SIN_POSAR = 10.0f; // pausa antes de reintentar

// =====================================================================
// Arranque
// =====================================================================

void Silueta::setup(ofxBox2d & box2d) {
	mundo = &box2d;
	quietoDesde = ofGetElapsedTimef();
}

// =====================================================================
// Contorno desde la profundidad de la Kinect
// =====================================================================

void Silueta::update(ofxKinect & kinect) {
	float ahora = ofGetElapsedTimef();

	// Fuente de profundidad
	if (usarProfundidad && kinect.isFrameNewDepth()) {
		if (++cuadro % PROCESAR_CADA == 0) cargarContornos(contornosDeProfundidad(kinect));
		return;
	}

	// Con cualquier fuente
	if (!contornos.empty() && ahora - tUltimoCuadro > SEGS_SIN_DATOS) cargarContornos(std::vector<ofPolyline>());
}

void Silueta::alternarFuente() {
	usarProfundidad = !usarProfundidad;
	cargarContornos(std::vector<ofPolyline>()); // empiezo de cero con la fuente nueva
}

// Recorta la profundidad a la banda de la persona, limpia el ruido
std::vector<ofPolyline> Silueta::contornosDeProfundidad(ofxKinect & kinect) {
	std::vector<ofPolyline> salida;
	const ofFloatPixels & dist = kinect.getDistancePixels(); // milimetros, 0 = sin dato
	if (!dist.isAllocated()) return salida;

	int w = (int)dist.getWidth();
	int mw = w / 2, mh = (int)dist.getHeight() / 2;
	if (!mascaraLista) {
		mascara.allocate(mw, mh);
		mascaraPix.allocate(mw, mh, OF_PIXELS_GRAY);
		mascaraLista = true;
	}

	// Blanco donde hay algo dentro de la banda, negro en el resto
	const float * src = dist.getData();
	unsigned char * dst = mascaraPix.getData();
	for (int y = 0; y < mh; y++) {
		for (int x = 0; x < mw; x++) {
			float mm = src[(y * 2) * w + x * 2];
			dst[y * mw + x] = (mm >= PROFUNDIDAD_MIN_MM && mm <= PROFUNDIDAD_MAX_MM) ? 255 : 0;
		}
	}
	mascara.setFromPixels(mascaraPix);
	mascara.dilate(); // cierra los huecos chicos que deja la Kinect
	mascara.erode(); // ...sin agrandar la figura

	buscador.findContours(mascara, (int)(mw * mh * AREA_MIN), mw * mh, MAX_CUERPOS, false, true);
	for (auto & blob : buscador.blobs) {
		ofPolyline contorno;
		for (auto & p : blob.pts) {
			contorno.addVertex((1.0f - p.x / mw) * ofGetWidth(), p.y / mh * ofGetHeight());
		}
		salida.push_back(contorno);
	}
	return salida;
}

// =====================================================================
// Cuerpo fisico
// =====================================================================

// Punto de entrada de las dos fuentes
void Silueta::cargarContornos(const std::vector<ofPolyline> & crudos) {
	float ahora = ofGetElapsedTimef();
	tUltimoCuadro = ahora;
	reconstruir(crudos);
	actualizarQuietud(ahora);
}

// Cada vez que llega un contorno nuevo se rehace todo
void Silueta::reconstruir(const std::vector<ofPolyline> & crudos) {
	for (auto & b : bordes)
		b->destroy();
	bordes.clear();
	contornos.clear();
	cajas.clear();
	borde.clear();
	normales.clear();
	visible.clear();

	float ancho = (float)ofGetWidth();
	float alto = (float)ofGetHeight();

	// 1) Simplifico el contorno y lo hago arrancar por la cabeza
	std::vector<ofPolyline> listos;
	float total = 0;
	for (ofPolyline c : crudos) {
		c.simplify(TOLERANCIA_PX);
		if (c.size() < 3) continue;
		std::vector<glm::vec3> v = c.getVertices();
		for (auto & p : v) {
			if (p.x <= BORDE_PANTALLA_PX)
				p.x = -EXTENSION_PX;
			else if (p.x >= ancho - BORDE_PANTALLA_PX)
				p.x = ancho + EXTENSION_PX;
			if (p.y <= BORDE_PANTALLA_PX)
				p.y = -EXTENSION_PX;
			else if (p.y >= alto - BORDE_PANTALLA_PX)
				p.y = alto + EXTENSION_PX;
		}
		std::rotate(v.begin(), std::min_element(v.begin(), v.end(), [](const glm::vec3 & a, const glm::vec3 & b) { return a.y < b.y; }), v.end());
		ofPolyline q;
		q.addVertices(v);
		q.close();
		total += q.getPerimeter();
		listos.push_back(q);
	}
	if (total <= 0) return;

	for (auto & q : listos) {
		// 2) Puntos parejos a lo largo del contorno
		int n = std::max(8, (int)(PUNTOS_BORDE * q.getPerimeter() / total));
		std::vector<glm::vec3> pts = q.getResampledByCount(n).getVertices();
		if (pts.size() > 3 && glm::distance(pts.front(), pts.back()) < 1.0f) pts.pop_back(); // sin punto repetido al cerrar
		ofPolyline r;
		r.addVertices(pts);
		r.close();

		// 3) El cuerpo fisico
		auto borde2d = std::make_shared<ofxBox2dEdge>();
		for (auto & p : pts)
			borde2d->addVertex(p.x, p.y);
		borde2d->addVertex(pts[0].x, pts[0].y); // cierro la cadena
		borde2d->setPhysics(0.0f, 0.4f, 0.0f); // estatico, rebote suave
		borde2d->create(mundo->getWorld());

		// Categoria propia de la silueta
		b2Filter filtro;
		filtro.categoryBits = CATEGORIA_SILUETA;
		borde2d->setFilterData(filtro);
		bordes.push_back(borde2d);

		// 4) Los lugares para posarse y hacia donde queda "afuera" en cada uno
		int cant = (int)pts.size();
		for (int i = 0; i < cant; i++) {
			glm::vec2 punto(pts[i]);
			glm::vec2 tangente = glm::vec2(pts[(i + 1) % cant]) - glm::vec2(pts[(i + cant - 1) % cant]);
			glm::vec2 normal = glm::normalize(glm::vec2(tangente.y, -tangente.x));
			if (r.inside(punto.x + normal.x * 4.0f, punto.y + normal.y * 4.0f)) normal = -normal; // si apunta para adentro
			borde.push_back(punto);
			normales.push_back(normal);
			visible.push_back(punto.x > MARGEN_POSADA_PX && punto.x < ancho - MARGEN_POSADA_PX && punto.y > MARGEN_POSADA_PX && punto.y < alto - MARGEN_POSADA_PX);
		}
		cajas.push_back(r.getBoundingBox());
		contornos.push_back(r);
	}
}

// Que tan cerca de la silueta esta un punto
Silueta::Cercania Silueta::cercania(glm::vec2 pos) const {
	Cercania c;
	float mejorSalida = 1e12f;
	for (size_t k = 0; k < contornos.size(); k++) {
		const ofRectangle & caja = cajas[k];
		float alcance = ALCANCE_REPULSION * 2.0f; // el mayor alcance posible
		if (pos.x < caja.getMinX() - alcance || pos.x > caja.getMaxX() + alcance || pos.y < caja.getMinY() - alcance || pos.y > caja.getMaxY() + alcance) continue;

		glm::vec2 cercano(contornos[k].getClosestPoint(glm::vec3(pos, 0)));
		float d = glm::distance(pos, cercano);
		if (d < c.distancia) {
			c.distancia = d;
			c.punto = cercano;
		}
		if (d < mejorSalida && caja.inside(pos.x, pos.y) && contornos[k].inside(pos.x, pos.y)) {
			mejorSalida = d;
			c.salida = cercano;
			c.adentro = true;
		}
	}
	return c;
}

// =====================================================================
// Quietud y agitacion
// =====================================================================

// Cada PERIODO_REFERENCIA segundos comparo el borde con el de la vez anterior
void Silueta::actualizarQuietud(float ahora) {
	if (borde.empty()) {
		referencia.clear();
		quietoDesde = ahora;
		movimiento = 0;
		agitada = false;
		quietud = 0;
		energia = 0;
		return;
	}
	if (referencia.empty()) {
		referencia = borde;
		tReferencia = ahora;
		quietoDesde = ahora;
	} else if (ahora - tReferencia >= PERIODO_REFERENCIA) {
		float alto = (float)ofGetHeight();
		float tol2 = (TOL_MOVIMIENTO * alto) * (TOL_MOVIMIENTO * alto);
		int movidos = 0;
		float suma = 0;
		for (const glm::vec2 & p : borde) {
			float mejor = 1e12f;
			for (const glm::vec2 & r : referencia) {
				float dx = p.x - r.x, dy = p.y - r.y;
				mejor = std::min(mejor, dx * dx + dy * dy);
			}
			suma += sqrt(mejor);
			if (mejor > tol2) movidos++;
		}

		// Moviendose / quieta (histeresis)
		movimiento = ofLerp(movimiento, movidos / (float)borde.size(), SUAVIZADO_MOVIMIENTO);
		if (movimiento > UMBRAL_MOVIMIENTO)
			agitada = true;
		else if (movimiento < UMBRAL_QUIETO)
			agitada = false;

		// Energia: velocidad media del borde
		float velocidad = (suma / borde.size()) / (ahora - tReferencia) / alto;
		energia = ofLerp(energia, ofMap(velocidad, ENERGIA_CALMA, ENERGIA_FRENETICA, 0.0f, 1.0f, true), 0.4f);

		referencia = borde;
		tReferencia = ahora;
	}

	if (agitada) quietoDesde = ahora; // mientras se mueve, la cuenta de quietud no avanza
	quietud = ofClamp((ahora - quietoDesde - SEGS_QUIETO) / SEGS_RAMPA, 0.0f, 1.0f);
}

// =====================================================================
// Polillas
// =====================================================================

glm::vec2 Silueta::puntoPosada(int slot, float radio) const {
	return borde[slot] + normales[slot] * (radio + 1.0f);
}

int Silueta::slotLibreMasCercano(glm::vec2 pos) const {
	int mejor = -1;
	float mejorDist = 1e12f;
	for (int i = 0; i < (int)borde.size(); i++) {
		if (ocupado[i]) continue;
		float dx = pos.x - borde[i].x, dy = pos.y - borde[i].y;
		float d = dx * dx + dy * dy;
		if (d < mejorDist) {
			mejorDist = d;
			mejor = i;
		}
	}
	return mejor;
}

void Silueta::liberar(Polilla & polilla) {
	polilla.despegar();
	polilla.setSlot(-1);
}

// Direccion de largo 1 que va de un punto a otro
static glm::vec2 direccionHacia(glm::vec2 desde, glm::vec2 hasta) {
	glm::vec2 d = hasta - desde;
	float largo = glm::length(d);
	return largo > 0.001f ? d / largo : glm::vec2(0, -1);
}

// Choque de una polilla con la silueta
bool Silueta::resolverChoque(Cuerpo & cuerpo, const Cercania & c, bool puedeApartarse) {
	glm::vec2 pos = cuerpo.getPosition();
	float radio = cuerpo.getRadius();
	if (c.adentro) {
		cuerpo.setAtraviesaSilueta(true);
		cuerpo.salirVolando(direccionHacia(pos, c.salida), c.distancia + radio + MARGEN_SALIDA_PX, TIEMPO_SALIDA, VEL_SALIDA_MAX);
		return false;
	}
	if (cuerpo.getAtraviesaSilueta()) {
		if (c.distancia > radio + MARGEN_SALIDA_PX)
			cuerpo.setAtraviesaSilueta(false);
		else if (puedeApartarse)
			cuerpo.empujar(direccionHacia(c.punto, pos), ACEL_SALIDA);
		return false;
	}
	return true;
}

// Cada polilla puede estar en uno de estos estados
void Silueta::actualizarPolillas(std::vector<std::shared_ptr<Polilla>> & polillas) {
	float ahora = ofGetElapsedTimef();

	// La velocidad de vuelo sigue la agitacion de la persona
	float dt = ofClamp(ofGetLastFrameTime(), 0.001f, 0.1f);
	float objetivo = borde.empty() ? 1.0f : ofMap(energia, 0.0f, 1.0f, FACTOR_CALMA, FACTOR_FRENETICA);
	factorSuave = ofLerp(factorSuave, objetivo, 1.0f - exp(-dt / SEGS_CAMBIO_VELOCIDAD));

	// La repulsion: se apaga cuando la persona lleva un rato quieta
	float quieto = borde.empty() ? 0.0f : ahora - quietoDesde;
	float pesoRepulsion = 1.0f - ofClamp((quieto - REPULSION_APAGA_DESDE) / REPULSION_APAGA_EN, 0.0f, 1.0f);
	float alcance = ALCANCE_REPULSION * (1.0f + energia);
	float aceleracion = ACEL_REPULSION * (1.0f + 2.0f * energia) * pesoRepulsion;

	int cantidad = (int)borde.size();
	ocupado.assign(cantidad, 0);
	for (int i = 0; i < cantidad; i++)
		if (!visible[i]) ocupado[i] = 1; // los lugares fuera de la pantalla no se pueden usar

	// Marco lugares tomados y suelto a las que ya no pueden posarse
	for (auto & polilla : polillas) {
		int s = polilla->getSlot();
		if (s < 0) continue;
		bool noLlega = !polilla->estaPosada() && ahora - polilla->getTSlot() > MAX_SEGS_HACIA_LUGAR;
		if (s >= cantidad || !visible[s] || quietud <= 0.0f || noLlega) {
			if (noLlega) polilla->setNoPosarHasta(ahora + SEGS_SIN_POSAR);
			liberar(*polilla);
			continue;
		}
		for (int k = std::max(0, s - SEPARACION_SLOTS); k <= std::min(cantidad - 1, s + SEPARACION_SLOTS); k++)
			ocupado[k] = 1;
	}

	for (auto & polilla : polillas) {
		if (polilla->estaComida()) continue; // se la comio un depredador
		glm::vec2 pos = polilla->getPosition();
		float radio = polilla->getRadius();
		Cercania c = cercania(pos);
		int s = polilla->getSlot();

		// Posada: se queda quieta, salvo que el borde se haya alejado
		if (polilla->estaPosada()) {
			if (!c.adentro && c.distancia <= radio + DISTANCIA_DESPEGUE_PX) continue;
			liberar(*polilla);
			s = -1;
		}

		if (s >= 0) {
			// Yendo a su lugar
			glm::vec2 destino = puntoPosada(s, radio);
			float d = glm::distance(pos, destino);
			bool tocando = c.distancia < radio + CONTACTO_PX;
			if (!c.adentro && (d < DISTANCIA_ATERRIZAJE_PX || (tocando && d < DISTANCIA_CONTACTO_PX))) {
				polilla->posar(pos); // se posa donde esta
				continue;
			}
			polilla->volarHacia(destino);
		} else if (cantidad > 0 && quietud > polilla->getUmbralPosada() && ahora >= polilla->getNoPosarHasta()) {
			// Libre y con la quietud suficiente
			s = slotLibreMasCercano(pos);
			if (s >= 0) {
				polilla->setSlot(s);
				for (int k = std::max(0, s - SEPARACION_SLOTS); k <= std::min(cantidad - 1, s + SEPARACION_SLOTS); k++)
					ocupado[k] = 1;
			}
		}

		// Choque con la silueta
		if (resolverChoque(*polilla, c, s < 0) && s < 0 && aceleracion > 0.0f && c.distancia < alcance) {
			float t = 1.0f - c.distancia / alcance;
			polilla->empujar(direccionHacia(c.punto, pos), aceleracion * t * t);
		}
	}
}

// =====================================================================
// Debug (solo en la vista de camara IR, tecla V)
// =====================================================================

void Silueta::dibujarDebug(float x, float y, float w, float h, bool textos) const {
	// Contornos escalados a la vista de camara
	ofPushMatrix();
	ofTranslate(x, y);
	ofScale(w / ofGetWidth(), h / ofGetHeight());
	ofNoFill();
	ofSetColor(90, 160, 255);
	for (auto & c : contornos)
		c.draw();
	ofPopMatrix();
	if (!textos) return; // sin textos: dejo solo el contorno

	float quieto = borde.empty() ? 0.0f : ofGetElapsedTimef() - quietoDesde;
	ofDrawBitmapStringHighlight(std::string("Silueta (S: cambiar) ") + (usarProfundidad ? "PROFUNDIDAD" : "MEDIAPIPE") + ": " + ofToString(contornos.size()) + "  movimiento " + ofToString(movimiento, 2) + "  quieto " + ofToString(quieto, 1) + " s", x, y - 44);
	ofDrawBitmapStringHighlight("energia " + ofToString(energia, 2) + "  velocidad polillas x" + ofToString(factorSuave, 2), x, y - 28);
}
