#include "Sapo.h"

// --- Cuerpo
static const float RADIO = 24.0f; // radio del cuerpo fisico en pixeles
static const float REBOTE = 0.1f;
static const float FRICCION = 1.0f; // se agarra al piso: no patina despues de caer

// --- Piso
static const float PISO = 0.88f; // altura del piso, fraccion del alto

// --- Saltos
static const float GRAVEDAD_PX = 2200.0f; // px/s2
static const float VEL_SALTO_PX = 700.0f; // con esto se elige cuanto dura el salto
static const float VY_MAX_PX = 1100.0f; // velocidad maxima hacia arriba
static const float VX_MAX_PX = 900.0f;
static const float PAUSA_PRESA_MIN = 0.6f; // pausa entre saltos cuando va por una presa
static const float PAUSA_PRESA_MAX = 1.0f;
static const float PAUSA_AZAR_MIN = 1.0f; // ...y cuando da saltitos al azar
static const float PAUSA_AZAR_MAX = 2.0f;
static const float SALTITO_MAX_PX = 260.0f; // lo mas lejos que llega un salto al azar

static const float LUZ_HUIDA = 0.3f; // luz a partir de la cual huye

// --- Zona de caza (alcance de sus saltos)
static const float ALCANCE_X = 0.30f; // alcance horizontal (fraccion del ancho)
static const float ALCANCE_Y = 300.0f; // alcance vertical sobre el piso (px)

//=========================================================================
Sapo::Sapo(ofxBox2d & box2d) {
	crear(box2d, RADIO, REBOTE, FRICCION);
	setCategoria(CATEGORIA_SAPO); // el piso solo choca con esta categoria
	crearPiso(box2d);
}

//=========================================================================
// Piso: arista estatica un poco mas ancha que la ventana
void Sapo::crearPiso(ofxBox2d & box2d) {
	if (m_piso) m_piso->destroy();
	float y = alturaPiso() + getRadius();
	m_piso = std::make_shared<ofxBox2dEdge>();
	m_piso->addVertex(-200.0f, y);
	m_piso->addVertex(ofGetWidth() + 200.0f, y);
	m_piso->setPhysics(0.0f, 0.0f, 1.0f); // estatico, sin rebote y con agarre
	m_piso->create(box2d.getWorld());

	b2Filter filtro;
	filtro.categoryBits = CATEGORIA_PISO;
	filtro.maskBits = CATEGORIA_SAPO;
	m_piso->setFilterData(filtro);
}

//=========================================================================
// Apoyado en el piso segun box2d
bool Sapo::tocandoPiso() {
	for (b2ContactEdge * contacto = body->GetContactList(); contacto; contacto = contacto->next) {
		if (contacto->other == m_piso->body && contacto->contact->IsTouching()) return true;
	}
	return false;
}

//=========================================================================
float Sapo::alturaPiso() const {
	return ofGetHeight() * PISO;
}

//=========================================================================
// La polilla mas cercana de las que estan a su alcance
Polilla * Sapo::presaAlAlcance(std::vector<std::shared_ptr<Polilla>> & polillas, glm::vec2 desde) const {
	float alcanceX = ofGetWidth() * ALCANCE_X;
	float alturaMax = alturaPiso() - ALCANCE_Y; // por encima de esto no llega
	Polilla * mejor = nullptr;
	float mejorDistancia = 1e12f;
	for (auto & polilla : polillas) {
		if (polilla->estaComida() || protegida(*polilla)) continue;
		glm::vec2 posicion = polilla->getPosition();
		if (fabsf(posicion.x - desde.x) > alcanceX || posicion.y < alturaMax) continue;
		float distancia = glm::distance(desde, posicion);
		if (distancia < mejorDistancia) {
			mejorDistancia = distancia;
			mejor = polilla.get();
		}
	}
	return mejor;
}

//=========================================================================
// Salto hacia un destino
void Sapo::saltarHacia(glm::vec2 destino) {
	glm::vec2 d = destino - getPosition();
	float T = ofClamp(glm::length(d) / VEL_SALTO_PX, 0.5f, 0.95f);
	float vx = ofClamp(d.x / T, -VX_MAX_PX, VX_MAX_PX);
	float vy = std::max(d.y / T - 0.5f * GRAVEDAD_PX * T, -VY_MAX_PX);
	float ppm = pxPorMetro();
	setVelocity(vx / ppm, vy / ppm);
}

//=========================================================================
void Sapo::moverse(std::vector<std::shared_ptr<Polilla>> & polillas, float dt, float ahora, bool cazando) {
	glm::vec2 posicion = getPosition();
	float ancho = (float)ofGetWidth();

	// Gravedad propia (el mundo no tiene)
	empujar(glm::vec2(0, 1), GRAVEDAD_PX / pxPorMetro());

	// Apoyado en el piso
	bool enSuelo = tocandoPiso();
	m_aire = ofLerp(m_aire, enSuelo ? 0.0f : 1.0f, 0.25f);

	// Salta si esta en el piso, ya paso su pausa y esta cazando
	if (!enSuelo || !cazando || ahora < m_actuaDesde) return;

	// Si lo alumbra una lampara, salta para el lado donde hay menos luz
	m_presa = presaAlAlcance(polillas, posicion);
	if (glm::length(m_huidaLuz) > LUZ_HUIDA) {
		m_presa = nullptr;
		float x = ofClamp(posicion.x + (m_huidaLuz.x >= 0 ? SALTITO_MAX_PX : -SALTITO_MAX_PX), getRadius(), ancho - getRadius());
		saltarHacia(glm::vec2(x, alturaPiso()));
		m_actuaDesde = ahora + ofRandom(PAUSA_PRESA_MIN, PAUSA_PRESA_MAX);
	} else if (m_presa) {
		saltarHacia(m_presa->getPosition());
		m_actuaDesde = ahora + ofRandom(PAUSA_PRESA_MIN, PAUSA_PRESA_MAX);
	} else {
		float x = ofClamp(posicion.x + ofRandom(-SALTITO_MAX_PX, SALTITO_MAX_PX), getRadius(), ancho - getRadius());
		saltarHacia(glm::vec2(x, alturaPiso())); // un saltito por el piso
		m_actuaDesde = ahora + ofRandom(PAUSA_AZAR_MIN, PAUSA_AZAR_MAX);
	}
}

//=========================================================================
// Dibujo del cuerpo en unidades del radio
void Sapo::dibujarCuerpo(float luz, float alpha) {
	float u = getRadius();

	const ofColor cuerpoOsc(20, 34, 13), cuerpoClaro(56, 82, 28);
	const ofColor vientreOsc(42, 54, 25), vientreClaro(92, 106, 52);

	auto cara = [&](glm::vec2 a, glm::vec2 b, glm::vec2 c, const ofColor & osc, const ofColor & claro, float faceta) {
		ofSetColor(color(osc, claro, luz, alpha, faceta));
		ofDrawTriangle(a.x * u, a.y * u, b.x * u, b.y * u, c.x * u, c.y * u);
	};

	// Ancas: un triangulo a cada lado
	for (float lado : { -1.0f, 1.0f }) {
		glm::vec2 pie((2.1f + 0.9f * m_aire) * lado, 0.95f + 1.5f * m_aire);
		cara({ 1.2f * lado, -0.1f }, pie, { 1.0f * lado, 0.95f }, cuerpoOsc, cuerpoClaro, 0.85f);
	}

	// Lomo: un cuadrilatero hecho con dos triangulos, y el vientre claro encima
	cara({ -1.5f, 0.95f }, { -1.0f, -0.6f }, { 1.0f, -0.6f }, cuerpoOsc, cuerpoClaro, 1.1f);
	cara({ -1.5f, 0.95f }, { 1.0f, -0.6f }, { 1.5f, 0.95f }, cuerpoOsc, cuerpoClaro, 0.9f);
	cara({ -0.9f, 0.95f }, { 0.9f, 0.95f }, { 0.0f, 0.2f }, vientreOsc, vientreClaro, 1.0f);

	// Ojos
	float luzOjos = std::max(luz, 0.75f);
	for (float lado : { -1.0f, 1.0f }) {
		ofSetColor(color(ofColor(190, 140, 28), ofColor(250, 205, 66), luzOjos, alpha));
		ofDrawCircle(0.65f * lado * u, -0.75f * u, 0.30f * u);
		ofSetColor(14, 12, 8, 255 * alpha);
		ofDrawCircle(0.65f * lado * u, -0.75f * u, 0.11f * u);
	}
}
