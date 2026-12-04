#pragma once

#include "ofMain.h"

// Paisaje de fondo en capas (solo visual, sin box2d)
class Paisaje {
public:
	// Genera todo el paisaje para una ventana de ancho x alto
	void setup(float ancho, float alto);

	// Mueve el viento y la bruma
	void update(float tiempo, float brillo, const ofVec2f lamparaPos[2], const float luz[2], const float radioHalo[2]);

	// Dibuja el paisaje en dos mitades, para poder meter algo entre las matas de pasto
	void dibujarFondo();
	// ...y despues el pasto de frente y las luciernagas de adelante
	void dibujarPastoFrente();

private:
	// Color base de una capa
	struct Tinta {
		float r, g, b, a;
	};

	struct Hoja { // una hoja de pasto
		float x, base, alto, ancho, curva;
	};

	struct Arbol {
		float x, base, alto, ancho;
		int tipo; // 0 = pinos apilados
		int pisos; // cuantos triangulos tiene el pino
		float fase; // para que cada arbol se mueva distinto
		float tono; // un poco mas claro o mas oscuro
	};

	struct Colina {
		float base, amplitud, frecuencia, desfase;
	};

	struct Estrella { // una mota de luz en el cielo
		float x, y, radio, fase, vel, brillo;
		float calido; // 0 = blanco azulado
	};

	struct Luciernaga {
		float x, y; // centro alrededor del que vuela
		float radioX, radioY; // cuanto se aleja de ese centro
		float vel, fase, velParpadeo, tam;
		bool delante; // true = pasa por delante del pasto de frente
	};

	void construirColinas();
	void construirArboles();
	void construirPasto();
	void construirEstrellas();
	void construirLuciernagas();
	float cresta(int colina, float x) const; // altura (y) del borde de la colina en esa posicion x

	void armarBruma(int i);
	void armarColina(int i);
	void armarArboles(int capa);
	void armarPasto(int capa);
	void armarEstrellas();
	void armarLuciernagas();

	// Color final de un punto
	ofFloatColor colorEn(const Tinta & t, float multiplicadorAlpha, float x, float y, float oscurecer = -1.0f) const;
	void triangulo(ofMesh & m, glm::vec3 a, ofFloatColor ca, glm::vec3 b, ofFloatColor cb, glm::vec3 c, ofFloatColor cc);
	// Un disco suave: opaco en el centro y transparente en el borde
	void disco(ofMesh & m, float x, float y, float radio, ofFloatColor centro, ofFloatColor borde, int lados = 8);

	float ancho = 1280, alto = 720;
	float tiempo = 0, brillo = 0;
	int cuadro = 0; // cuenta los cuadros
	float lampX[2] = { 0, 0 }, lampY[2] = { 0, 0 }, lampLuz[2] = { 0, 0 }, lampRadio[2] = { 100, 100 };

	Colina colinas[2];
	std::vector<Arbol> arboles[2];
	std::vector<Hoja> pasto[3];
	std::vector<Estrella> estrellas;
	std::vector<Luciernaga> luciernagas;

	ofMesh mBruma[3], mColina[2], mArbol[2], mPasto[3];
	ofMesh mEstrellas, mLuciernaga[2]; // [0] = detras del pasto de frente
};
