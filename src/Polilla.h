
#pragma once

#include "Cuerpo.h"

// Cantidad de posiciones que guarda la estela
const int LARGO_ESTELA = 14;

// Comportamiento de orbita
const float ORBITA_MIN_SEGS = 10.0f; // minimo que permanece en orbita
const float ORBITA_MAX_SEGS = 30.0f; // maximo que permanece en orbita
const float COOLDOWN_MIN_SEGS = 5.0f; // minimo que tarda en poder volver a ser atraida
const float COOLDOWN_MAX_SEGS = 35.0f; // maximo que tarda en poder volver a ser atraida
const float GRACIA_ORBITA_SEGS = 3.0f; // tolerancia al salir un instante de la orbita

class Polilla : public Cuerpo {
public:
	// El tipo decide el tamano
	Polilla(ofxBox2d & box2d, float x, float y, int tipo);
	~Polilla();

	// --- Fuerzas (todas se suman con addForce y box2d las divide por la masa)
	void atraerHacia(glm::vec2 atractor, float intensidad); // intensidad negativa = repulsion
	void aplicarArrastre(float coeficiente); // el aire frena mas a las grandes
	void aplicarImpulso(float coeficiente, float actividad); // el aleteo la empuja hacia donde va
	void aplicarRuido(float intensidad); // ruido de Perlin: desvia el vuelo
	void aplicarOndulacion(float intensidad); // ruido de Perlin de costado

	void update();

	void dibujarEstela(float brillo, float opacidad = 1.0f); // opacidad de 0 a 1
	void dibujar(float brillo, float opacidad = 1.0f);

	// La cercania a la luz
	void setCercania(float cercania);

	// --- Orbita, cooldown y sonido
	int getTipo() const; // 0 = grande, 1 = chica
	bool getEnOrbita() const; // true si esta girando alrededor de una lampara
	int getLampOrbita() const; // con que lampara orbita
	int getParcial() const; // numero de armonico que le toca

	void entrarEnOrbita(int lampara, int parcial, float ahora); // sortea cuanto se va a quedar
	void salirDeOrbita(float ahora); // se fue sola o se apago la lampara
	bool tiempoCumplido(float ahora) const; // true si ya paso su tiempo de orbita
	void expulsar(float ahora); // sale de la orbita y sortea su cooldown
	bool estaBloqueada(int lampara, float ahora) const; // true si todavia no puede volver a ser atraida

	// --- Posarse sobre la silueta de la persona
	void volarHacia(glm::vec2 destino); // vuela hacia un punto y va frenando
	int getSlot() const; // lugar del borde de la silueta al que va
	void setSlot(int slot);
	float getTSlot() const; // cuando empezo a ir a su lugar
	float getNoPosarHasta() const; // hasta cuando no intenta posarse
	void setNoPosarHasta(float hasta);
	float getUmbralPosada() const; // quietud necesaria para posarse
	bool estaPosada() const;
	void posar(glm::vec2 punto); // se queda quieta en ese punto
	void despegar(); // vuelve a ser dinamico y sale volando

	// --- Depredadores (lo maneja ofApp)
	bool estaComida() const { return m_comida; }
	void comer(); // un depredador la atrapo
	void revivir(float x, float y); // vuelve a la obra en ese lugar

	// Voz del parcial: la ganancia sube y baja de a poco para que no haya clicks
	int getLampSonido() const; // ultima lampara con la que sono
	float getGanancia() const; // 0 a 1
	void suavizarGanancia(); // ganancia hacia 1 en orbita, 0 fuera
	bool getVozAbierta() const; // true si Plugdata tiene esta voz sonando
	void setVozAbierta(bool abierta);

private:
	int m_tipo; // 0 = grande, 1 = chica
	bool m_comida; // se la comio un depredador
	int m_lampOrbita; // lampara que orbita ahora
	int m_parcial; // armonico asignado mientras orbita
	int m_lampSonido; // lampara a la que pertenece su voz
	int m_slot; // lugar del borde de la silueta
	float m_tSlot; // cuando se le dio ese lugar
	float m_noPosarHasta; // no intenta posarse antes de este momento
	bool m_posada; // quieta sobre la silueta
	float m_umbralPosada; // quietud que necesita para empezar a posarse
	int m_ultimaLampara; // ultima lampara que orbito
	float m_tSalida; // cuando salio de la orbita por ultima vez
	float m_orbitaHasta; // momento en que se cumple su tiempo de orbita
	float m_bloqueadaHasta[2]; // hasta cuando no puede ser atraida por cada lampara
	float m_ganancia; // volumen de su parcial
	bool m_vozAbierta; // Plugdata tiene su voz sonando
	float m_tamano; // tamano de dibujo en pixeles
	float m_tiempoRuido; // cada polilla tiene su propio "reloj" de ruido
	float m_faseAleteo; // en que punto del aleteo esta
	float m_frecuenciaAleteo; // que tan rapido bate las alas
	float m_cercania; // 0 = lejos de la luz
	float m_rapidezCrucero; // velocidad (m/s) a la que le gusta volar
	float m_afinidad; // que tantas ganas tiene de ir a la luz
	glm::vec2 m_estela[LARGO_ESTELA]; // ultimas posiciones
};
