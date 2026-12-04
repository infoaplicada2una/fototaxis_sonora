#pragma once

#include "Depredador.h"

// Categoria de colision del piso del sapo
const uint16_t CATEGORIA_PISO = 0x0004;
const uint16_t CATEGORIA_SAPO = 0x0008;

// El sapo: salta por el piso y caza polillas a su alcance
class Sapo : public Depredador {
public:
	Sapo(ofxBox2d & box2d);

	float alturaPiso() const; // y del centro del sapo apoyado

	// Piso estatico de box2d (solo choca el sapo)
	void crearPiso(ofxBox2d & box2d);

private:
	void moverse(std::vector<std::shared_ptr<Polilla>> & polillas, float dt, float ahora, bool cazando) override;
	void dibujarCuerpo(float luz, float alpha) override;
	Polilla * presaAlAlcance(std::vector<std::shared_ptr<Polilla>> & polillas, glm::vec2 desde) const;
	void saltarHacia(glm::vec2 destino);
	bool tocandoPiso(); // true si box2d dice que esta apoyado en el piso

	std::shared_ptr<ofxBox2dEdge> m_piso;
	float m_aire = 0; // 0 = apoyado en el piso
};
