#pragma once

#include "Cuerpo.h"
#include "Polilla.h"
#include <functional>

// Categoria de colision de la "boca" de los depredadores
const uint16_t CATEGORIA_BOCA = 0x0010;
const uint16_t CATEGORIA_POLILLA = 0x0001;

// Un depredador es un cuerpo de box2d que caza polillas
class Depredador : public Cuerpo {
public:
	virtual ~Depredador() { }

	void aparecer(glm::vec2 posicion); // aparece en ese lugar
	void irse(); // se empieza a desvanecer y deja de cazar
	void retirar(); // se va ya, sin fade

	bool estaActivo() const { return m_estado != FUERA; } // false cuando ya se fue del todo
	bool estaSaliendo() const { return m_estado == SALIENDO; }
	float segsEnPantalla() const; // desde que aparecio
	float getPresencia() const { return m_opacidad; } // 0 = no esta, 1 = esta del todo

	// Cuanto alumbran las lamparas un punto, de 0 a 1 (lo asigna la obra al crearlo)
	std::function<float(glm::vec2)> luzEn = [](glm::vec2) { return 0.0f; };

	// Se llama una vez por cuadro, antes de que avance box2d
	void actualizar(std::vector<std::shared_ptr<Polilla>> & polillas, float dt);

	// iluminacion: de 0 a 1, cuanto lo alumbran las lamparas
	void dibujar(float iluminacion, float opacidad);

protected:
	// Crea el cuerpo de box2d
	void crear(ofxBox2d & box2d, float radio, float rebote, float friccion);

	// Fuerzas y rumbo. Se llama siempre que esta en pantalla
	virtual void moverse(std::vector<std::shared_ptr<Polilla>> & polillas, float dt, float ahora, bool cazando) = 0;

	// Dibuja el cuerpo con el origen en su centro
	virtual void dibujarCuerpo(float luz, float alpha) = 0;

	// Color entre uno oscuro y uno claro segun la luz
	static ofColor color(const ofColor & oscuro, const ofColor & claro, float luz, float alpha, float faceta = 1.0f);

	// true si la polilla esta alumbrada
	bool protegida(Polilla & polilla) const;

	glm::vec2 m_huidaLuz = glm::vec2(0, 0); // hacia donde lo manda la luz

	bool m_respetaBordes = true; // false = puede salir de la ventana

	Polilla * m_presa = nullptr; // la polilla que esta persiguiendo
	float m_actuaDesde = 0; // no elige presa ni salta antes de este momento

private:
	enum Estado { FUERA, ENTRANDO, ACTIVO, SALIENDO };

	void repelerPorLuz();
	void comerPorContacto(std::vector<std::shared_ptr<Polilla>> & polillas, float ahora);

	Estado m_estado = FUERA;
	float m_opacidad = 0; // fade propio de entrada y salida
	float m_tAparicion = 0;
};
