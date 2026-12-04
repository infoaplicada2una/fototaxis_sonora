#include "Depredador.h"

static const float SEGS_FADE_ENTRADA = 1.2f; // fade de entrada
static const float SEGS_FADE_SALIDA = 1.5f; // fade de salida
static const float SEGS_RECONOCER = 1.5f; // espera tras aparecer
static const float PAUSA_ENTRE_PRESAS = 0.7f; // pausa tras comer
static const float LUZ_PROTEGE = 0.25f; // luz que protege a una polilla
static const float ACEL_LUZ_PX = 4500.0f; // px/s2 de repulsion de la luz
static const float MUESTREO_LUZ_PX = 24.0f; // distancia entre las muestras de luz
static const float LUZ_MINIMA = 0.3f; // color minimo a oscuras

//=========================================================================
void Depredador::crear(ofxBox2d & box2d, float radio, float rebote, float friccion) {
	setPhysics(1.0, rebote, friccion);
	setup(box2d.getWorld(), -1000, -1000, radio);
	body->SetFixedRotation(true); // no gira al chocar: se dibuja siempre derecho
	body->SetBullet(true); 

	// Grupo -1, igual que las polillas
	setCategoria(CATEGORIA_POLILLA);

	// La silueta de la persona no los frena
	setAtraviesaSilueta(true);

	// La boca: un circulo sensor igual al cuerpo
	b2CircleShape circulo;
	circulo.m_radius = body->GetFixtureList()->GetShape()->m_radius;
	b2FixtureDef boca;
	boca.shape = &circulo;
	boca.isSensor = true;
	boca.filter.categoryBits = CATEGORIA_BOCA;
	boca.filter.maskBits = CATEGORIA_POLILLA;
	body->CreateFixture(&boca);

	body->SetActive(false); // no existe en el mundo hasta que aparece
}

//=========================================================================
void Depredador::aparecer(glm::vec2 posicion) {
	float ahora = ofGetElapsedTimef();
	body->SetActive(true);
	setPosition(posicion.x, posicion.y);
	setVelocity(0, 0);
	m_estado = ENTRANDO;
	m_opacidad = 0;
	m_tAparicion = ahora;
	m_actuaDesde = ahora + SEGS_RECONOCER;
	m_presa = nullptr;
}

//=========================================================================
void Depredador::irse() {
	if (m_estado == ENTRANDO || m_estado == ACTIVO) m_estado = SALIENDO;
}

//=========================================================================
void Depredador::retirar() {
	m_estado = FUERA;
	m_opacidad = 0;
	m_presa = nullptr;
	setVelocity(0, 0);
	body->SetActive(false);
}

//=========================================================================
float Depredador::segsEnPantalla() const {
	return ofGetElapsedTimef() - m_tAparicion;
}

//=========================================================================
void Depredador::actualizar(std::vector<std::shared_ptr<Polilla>> & polillas, float dt) {
	if (m_estado == FUERA) return;
	float ahora = ofGetElapsedTimef();

	// Fade de entrada y de salida
	if (m_estado == ENTRANDO) {
		m_opacidad = std::min(1.0f, m_opacidad + dt / SEGS_FADE_ENTRADA);
		if (m_opacidad >= 1.0f) m_estado = ACTIVO;
	} else if (m_estado == SALIENDO) {
		m_opacidad -= dt / SEGS_FADE_SALIDA;
		if (m_opacidad <= 0.0f) {
			retirar();
			return;
		}
	}

	if (m_respetaBordes) evitarBordes(ofGetWidth(), ofGetHeight());
	bool cazando = m_estado == ACTIVO;
	repelerPorLuz();
	moverse(polillas, dt, ahora, cazando);
	if (cazando) comerPorContacto(polillas, ahora);
}

//=========================================================================
// La luz lo repele hacia donde baja
void Depredador::repelerPorLuz() {
	glm::vec2 p = getPosition();
	float luz = luzEn(p);
	glm::vec2 hacia(luzEn(p - glm::vec2(MUESTREO_LUZ_PX, 0)) - luzEn(p + glm::vec2(MUESTREO_LUZ_PX, 0)),
		luzEn(p - glm::vec2(0, MUESTREO_LUZ_PX)) - luzEn(p + glm::vec2(0, MUESTREO_LUZ_PX)));
	if (luz <= 0.0f) {
		m_huidaLuz = glm::vec2(0, 0);
		return;
	}
	if (glm::length(hacia) < 1e-5f) hacia = glm::vec2(0, -1); // en un punto simetrico no hay pendiente
	float largo = glm::length(hacia);
	m_huidaLuz = hacia / largo * ofClamp(luz * 4.0f, 0.0f, 1.0f); // con muy poca luz ya la siente
	empujar(hacia / largo, ACEL_LUZ_PX / pxPorMetro() * glm::length(m_huidaLuz));
}

//=========================================================================
bool Depredador::protegida(Polilla & polilla) const {
	return luzEn(glm::vec2(polilla.getPosition())) > LUZ_PROTEGE;
}

//=========================================================================
// Come las polillas que tocan la boca
void Depredador::comerPorContacto(std::vector<std::shared_ptr<Polilla>> & polillas, float ahora) {
	std::vector<Polilla *> tocadas;
	for (b2ContactEdge * contacto = body->GetContactList(); contacto; contacto = contacto->next) {
		if (!contacto->contact->IsTouching()) continue;
		for (auto & polilla : polillas) {
			if (polilla->body == contacto->other && !polilla->estaComida()) tocadas.push_back(polilla.get());
		}
	}

	for (Polilla * polilla : tocadas) {
		if (polilla == m_presa) m_presa = nullptr;
		polilla->comer();
		m_actuaDesde = ahora + PAUSA_ENTRE_PRESAS;
	}
}

//=========================================================================
void Depredador::dibujar(float iluminacion, float opacidad) {
	float alpha = m_opacidad * opacidad;
	if (m_estado == FUERA || alpha < 0.01f) return;

	glm::vec2 posicion = getPosition();
	ofPushMatrix();
	ofTranslate(posicion.x, posicion.y);
	dibujarCuerpo(ofLerp(LUZ_MINIMA, 1.0f, iluminacion), alpha);
	ofPopMatrix();
}

//=========================================================================
ofColor Depredador::color(const ofColor & oscuro, const ofColor & claro, float luz, float alpha, float faceta) {
	ofColor c = oscuro.getLerped(claro, luz);
	c.r = ofClamp(c.r * faceta, 0, 255);
	c.g = ofClamp(c.g * faceta, 0, 255);
	c.b = ofClamp(c.b * faceta, 0, 255);
	c.a = 255 * alpha;
	return c;
}
