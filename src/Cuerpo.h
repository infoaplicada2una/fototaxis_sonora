#pragma once

#include "ofMain.h"
#include "ofxBox2d.h"

// Categoria de colision del cuerpo de la silueta
const uint16_t CATEGORIA_SILUETA = 0x0002;

// Lo que comparten los cuerpos moviles de la obra
class Cuerpo : public ofxBox2dCircle {
public:
	Cuerpo();

	void evitarBordes(float ancho, float alto); // paredes suaves; si quedo afuera de la ventana
	void empujar(glm::vec2 direccion, float aceleracion); // empuje en esa direccion
	void salirVolando(glm::vec2 direccion, float distanciaPx, float tiempo, float maxMps); // velocidad para recorrer esa distancia en ese tiempo

	void setAtraviesaSilueta(bool atraviesa); // true = mientras sale de adentro de la silueta
	bool getAtraviesaSilueta() const;
	void setFantasma(bool fantasma); // true = no choca con nada
	void setCategoria(uint16_t categoria); // categoria de colision propia

	float pxPorMetro(); // la escala de box2d

private:
	void actualizarMascara(); // con quien choca ahora
	void aplicarFiltro(); // pasa categoria y mascara al filtro de box2d

	bool m_atraviesaSilueta; // esta saliendo de adentro de la silueta
	bool m_fuera; // quedo afuera de la ventana
	bool m_fantasma; // no choca con nada
	uint16_t m_mascara; // con quien choca ahora
	uint16_t m_categoria; // que es para box2d (para los demas cuerpos)
};
