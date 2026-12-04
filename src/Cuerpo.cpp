#include "Cuerpo.h"

//=========================================================================
Cuerpo::Cuerpo()
	: m_atraviesaSilueta(false)
	, m_fuera(false)
	, m_fantasma(false)
	, m_mascara(0xFFFF)
	, m_categoria(0x0001) {
}

//=========================================================================
float Cuerpo::pxPorMetro() {
	return getRadius() / body->GetFixtureList()->GetShape()->m_radius;
}

//=========================================================================
// Paredes suaves
void Cuerpo::evitarBordes(float ancho, float alto) {
	float margen = 60;
	float empuje = 0.2; // Newtons por cada pixel que entra en el margen
	float maxEntrada = 90; // tope del empuje
	glm::vec2 posicion = getPosition();

	// Si quedo afuera de la ventana no choca hasta volver
	bool afuera = posicion.x < 0 || posicion.x > ancho || posicion.y < 0 || posicion.y > alto;
	bool adentroBien = posicion.x > 30 && posicion.x < ancho - 30 && posicion.y > 30 && posicion.y < alto - 30;
	if (afuera && !m_fuera) {
		m_fuera = true;
		actualizarMascara();
	} else if (m_fuera && adentroBien) {
		m_fuera = false;
		actualizarMascara();
	}

	if (posicion.x < margen) {
		addForce(glm::vec2(std::min(margen - posicion.x, maxEntrada) * empuje, 0), 1.0);
	}
	if (posicion.x > ancho - margen) {
		addForce(glm::vec2(-std::min(posicion.x - (ancho - margen), maxEntrada) * empuje, 0), 1.0);
	}
	if (posicion.y < margen) {
		addForce(glm::vec2(0, std::min(margen - posicion.y, maxEntrada) * empuje), 1.0);
	}
	if (posicion.y > alto - margen) {
		addForce(glm::vec2(0, -std::min(posicion.y - (alto - margen), maxEntrada) * empuje), 1.0);
	}
}

//=========================================================================
// Empuje con aceleracion en m/s2
void Cuerpo::empujar(glm::vec2 direccion, float aceleracion) {
	addForce(direccion * (float)body->GetMass() * aceleracion, 1.0);
}

//=========================================================================
// Sale en la direccion dada con la velocidad justa para recorrer 'distanciaPx'
void Cuerpo::salirVolando(glm::vec2 direccion, float distanciaPx, float tiempo, float maxMps) {
	float velocidad = std::min(distanciaPx / pxPorMetro() / tiempo, maxMps);
	setVelocity(direccion.x * velocidad, direccion.y * velocidad);
}

//=========================================================================
bool Cuerpo::getAtraviesaSilueta() const { return m_atraviesaSilueta; }

//=========================================================================
void Cuerpo::setAtraviesaSilueta(bool atraviesa) {
	if (atraviesa == m_atraviesaSilueta) return;
	m_atraviesaSilueta = atraviesa;
	actualizarMascara();
}

//=========================================================================
void Cuerpo::setFantasma(bool fantasma) {
	if (fantasma == m_fantasma) return;
	m_fantasma = fantasma;
	actualizarMascara();
}

//=========================================================================
void Cuerpo::setCategoria(uint16_t categoria) {
	m_categoria = categoria;
	aplicarFiltro();
}

//=========================================================================
// Con quien choca (el filtro de box2d)
void Cuerpo::actualizarMascara() {
	uint16_t mascara = (m_fuera || m_fantasma) ? 0x0000 : (m_atraviesaSilueta ? (0xFFFF & ~CATEGORIA_SILUETA) : 0xFFFF);
	if (mascara == m_mascara) return;
	m_mascara = mascara;
	aplicarFiltro();
}

//=========================================================================
void Cuerpo::aplicarFiltro() {
	b2Filter filtro;
	filtro.groupIndex = -1;
	filtro.categoryBits = m_categoria;
	filtro.maskBits = m_mascara;
	for (b2Fixture * forma = body->GetFixtureList(); forma; forma = forma->GetNext())
		if (!forma->IsSensor()) forma->SetFilterData(filtro); // los sensores (la "boca" de los depredadores) tienen
}
