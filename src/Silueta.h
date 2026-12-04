#pragma once

#include "Polilla.h"
#include "ofMain.h"
#include "ofxBox2d.h"
#include "ofxKinect.h"
#include "ofxOpenCv.h"

// La silueta de la persona
class Silueta {
public:
	// Que ve la Kinect como "persona"
	static constexpr float PROFUNDIDAD_MIN_MM = 600.0f;
	static constexpr float PROFUNDIDAD_MAX_MM = 2600.0f;

	void setup(ofxBox2d & box2d);

	// Se llama una vez por cuadro, despues de kinect.update()
	void update(ofxKinect & kinect);

	// Reemplaza el cuerpo fisico por estos contornos
	void cargarContornos(const std::vector<ofPolyline> & crudos);

	// Cambia entre MediaPipe y profundidad
	void alternarFuente();
	bool usaProfundidad() const { return usarProfundidad; }

	// Hay alguien: se ve al menos un contorno
	bool hayCuerpo() const { return !contornos.empty(); }

	// Decide que polillas se posan, cuales vuelan hacia la silueta y cuales se van
	void actualizarPolillas(std::vector<std::shared_ptr<Polilla>> & polillas);

	// Multiplicador de la velocidad de vuelo de las polillas
	float factorVelocidad() const { return factorSuave; }

	// Que tan agitada es la persona, de 0 (calma o nadie) a 1 (frenetica)
	float getEnergia() const { return energia; }

	// Contorno y datos de quietud dentro de la vista de camara IR
	void dibujarDebug(float x, float y, float w, float h, bool textos = true) const;

private:
	// Que tan cerca de la silueta esta un punto
	struct Cercania {
		bool adentro = false; // esta dentro de algun contorno
		float distancia = 1e9f; // al borde mas cercano
		glm::vec2 punto; // ese punto del borde
		glm::vec2 salida; // si esta adentro: el punto del borde
	};

	std::vector<ofPolyline> contornosDeProfundidad(ofxKinect & kinect);
	void reconstruir(const std::vector<ofPolyline> & crudos);
	void actualizarQuietud(float ahora);
	Cercania cercania(glm::vec2 pos) const;
	int slotLibreMasCercano(glm::vec2 pos) const;
	glm::vec2 puntoPosada(int slot, float radio) const; // donde se queda una polilla de ese radio
	void liberar(Polilla & polilla); // despega y suelta su lugar en el borde
	bool resolverChoque(Cuerpo & cuerpo, const Cercania & c, bool puedeApartarse); // true si el cuerpo esta libre

	ofxBox2d * mundo = nullptr;
	std::vector<std::shared_ptr<ofxBox2dEdge>> bordes; // el cuerpo fisico: una cadena de aristas por contorno

	std::vector<ofPolyline> contornos; // contornos ya limpios
	std::vector<ofRectangle> cajas; // caja de cada contorno
	std::vector<glm::vec2> borde; // los "lugares" donde se pueden posar
	std::vector<glm::vec2> normales; // hacia afuera de la silueta en cada lugar
	std::vector<char> visible; // el lugar esta dentro de la pantalla
	std::vector<char> ocupado; // lugares tomados (por cuadro)

	// quietud y agitacion
	std::vector<glm::vec2> referencia; // el borde de hace PERIODO_REFERENCIA segundos
	float tReferencia = 0;
	float quietoDesde = 0; // desde cuando no hay movimiento
	float movimiento = 0; // fraccion del borde que se movio mucho
	bool agitada = false; // la persona se esta moviendo
	float quietud = 0; // 0 = en movimiento o menos de SEGS_QUIETO quieta
	float energia = 0; // 0 = calma, 1 = frenetica
	float factorSuave = 1.0f; // lo que devuelve factorVelocidad()

	bool usarProfundidad = true; // true = profundidad de la Kinect
	float tUltimoCuadro = 0; // cuando llegaron los ultimos datos de la fuente

	// profundidad
	ofxCvGrayscaleImage mascara;
	ofxCvContourFinder buscador;
	ofPixels mascaraPix;
	bool mascaraLista = false;
	int cuadro = 0;
};
