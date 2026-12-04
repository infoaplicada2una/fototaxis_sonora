#pragma once

#include "Depredador.h"

// El buho: vuela, patrulla arriba y caza polillas cercanas
class Buho : public Depredador {
public:
	Buho(ofxBox2d & box2d);

private:
	void moverse(std::vector<std::shared_ptr<Polilla>> & polillas, float dt, float ahora, bool cazando) override;
	void dibujarCuerpo(float luz, float alpha) override;
	Polilla * presaCercana(std::vector<std::shared_ptr<Polilla>> & polillas, glm::vec2 desde) const;
	glm::vec2 lejosDeLuz(glm::vec2 desde) const;

	glm::vec2 m_rumbo; // hacia donde patrulla cuando no tiene presa
	float m_cambiaRumboEn = 0; // cuando elige otro rumbo de patrulla
	float m_reelegirEn = 0; // cuando vuelve a mirar cual es la presa mas cercana
	float m_fase = 0; // en que punto del aleteo esta
};
