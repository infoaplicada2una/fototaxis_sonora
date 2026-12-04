#pragma once

// winsock2 va primero (Windows)
#include <winsock2.h>
#include <ws2tcpip.h>

#include <atomic>

#include "Paisaje.h" // el campo de fondo: pasto
#include "Polilla.h" // las polillas, cada una es un objeto fisico de box2d
#include "Buho.h" // depredador: vuela y caza
#include "Sapo.h" // depredador: salta por el piso y caza
#include "Silueta.h" // la silueta invisible de la persona
#include "ofMain.h"
#include "ofxBox2d.h" // fisica (la usan las polillas y los focos)
#include "ofxKinect.h"
#include "ofxNetwork.h"
#include "ofxOsc.h"

// Datos de seguimiento de una mano
struct HandInfo {
	ofVec2f palm; // donde esta el centro de la palma
	float ratio = 0; // que tan abierta esta
	bool open = true; // si la considero abierta o cerrada
	float lastSeen = -1000; // ultima vez vista (s)
	float distMM = 0; // a que distancia esta del sensor
	bool distValid = false; // si tengo un dato de distancia confiable
	int distMiss = 0; // cuantos cuadros seguidos me falto el dato
	float proximity = 0; // 0 = lejos, 1 = muy cerca
};

class ofApp : public ofBaseApp {
public:
	// --- las funciones que openFrameworks llama solo
	void setup(); // se ejecuta una vez al arrancar
	void update(); // se ejecuta en cada cuadro
	void draw(); // se ejecuta en cada cuadro
	void exit(); // se ejecuta al cerrar
	void keyPressed(int key); // se ejecuta cuando aprieto una tecla
	void windowResized(int w, int h); // se ejecuta si cambia el tamano de la ventana

	// --- tracker (el programa de Python que encuentra las manos)
	void launchTracker(); // abre el tracker sin ventana
	void restartTracker(); // cierra los trackers viejos y abre uno nuevo
	void sendFrameToTracker(); // le mando la imagen IR actual
	const ofPixels & imagenIR(); // la imagen IR de la Kinect siempre en un solo canal

	// --- manos y lamparas
	void processHands(ofxOscMessage & m); // interpreta las manos que manda el tracker
	void processSilueta(ofxOscMessage & m); // interpreta los contornos de la persona
	bool manoVisible(int i) const; // true si el tracker vio la mano i hace muy poco
	bool lampActiva(int i) const; // true si la lampara i tiene luz
	void updateLamps(); // muevo y prendo/apago las lamparas
	void updateFondo(); // aclaro u oscurezco el fondo
	void dibujarHalo(int i); // halo de luz de la lampara i
	void dibujarLampara(int i); // foco de la lampara i
	void dibujarVistaCamara(); // vista de la camara IR
	void actualizarProfundidad(); // pasa la profundidad de la Kinect a una textura
	void dibujarVistaProfundidad(); // vista de la profundidad

	// Pantalla de inicio
	void cargarFuentes(); // carga la tipografia y parte los textos
	void actualizarFase(float dt); // decide si estoy en reposo o en la obra
	void dibujarInicio(float opacidad); // poema e instruccion
	void reiniciarObra(); // al volver al reposo

	// Depredadores: cada tanto aparece uno de los dos, caza un rato y se va
	void actualizarDepredadores(float dt);
	void aparecerDepredador(); // elige el tipo y hace aparecer al proximo depredador
	void enviarSonidoDepredador(); // el sonido del que esta en pantalla
	float iluminacion(glm::vec2 punto) const; // cuanto alumbran las lamparas ese punto

	// --- polillas y fisica
	float intensidadLampara(int i) const; // cuanta atraccion tiene la lampara i
	void updateFocos(); // muevo los focos fisicos y los vuelvo solidos
	void updatePolillas(); // aplico las fuerzas a cada polilla

	// --- sonido (Plugdata)
	void updateZonas(); // veo en que zona de la pantalla esta cada lampara
	void updateOrbitas(); // quien orbita a quien
	int armonicoLibre(int lampara); // primer armonico libre de esa lampara
	void enviarPlugdata(); // mando por OSC lo que Plugdata necesita

	// --- Kinect
	ofxKinect kinect;
	float angle; // inclinacion del motor

	// --- comunicacion con el tracker
	ofxOscReceiver receiver; // por aca me llegan las manos
	ofxOscSender sender; // por aca le mando datos a Plugdata
	ofxTCPServer server; // por aca le sirvo las imagenes IR
	std::vector<char> sendBuf; // buffer donde armo cada imagen antes de mandarla

	// --- reposo / obra
	bool enReposo; // true = pantalla de inicio
	float obra; // 0 = reposo, 1 = obra completa
	float segsManoAbierta; // cuanto lleva una mano abierta en reposo
	float segsSinPresencia; // cuanto lleva la obra sin nadie delante
	ofTrueTypeFont fuentePoema, fuenteGuia;
	bool fuentesListas;
	std::vector<std::string> renglonesPoema, renglonesGuia;

	bool trackerMissing; // true si no encontre el tracker instalado
	std::atomic<bool> reiniciando { false }; // hay un reinicio del tracker en curso
	std::atomic<bool> relanzarTracker { false }; // ya cerre los viejos

	// --- estado de las manos y las lamparas
	HandInfo hands[2];
	float luz[2]; // brillo de cada lampara
	float radioHalo[2]; // tamano actual del halo de cada lampara
	ofVec2f ultimoDestino[2]; // donde estaba la mano en la deteccion anterior
	bool lamparaSigue[2] = { false, false }; // la mano se veia en el cuadro anterior
	ofVec2f lamparaVel[2]; // velocidad con la que se mueve cada lampara
	ofVec2f lamparaPos[2]; // posicion de cada lampara en pantalla
	float brillo; // 0 = fondo oscuro, 1 = fondo claro

	// --- sonido: la fundamental de cada lampara
	int zonaNota[2]; // zona horizontal de cada lampara
	int zonaOctava[2]; // zona vertical de cada lampara
	float fundamentalHz[2]; // frecuencia que le corresponde a la zona actual
	float fundamentalSuave[2]; // la misma pero con glide entre notas
	float ajusteDb[2]; // ajuste de volumen de la zona actual

	// --- paisaje de fondo
	Paisaje paisaje;

	// --- fisica con box2d
	ofxBox2d box2d; // el mundo fisico
	ofxBox2dCircle focos[2]; // el foco fisico de cada lampara
	bool focoSolido[2]; // true si las polillas pueden chocar con el foco
	vector<shared_ptr<Polilla>> polillas; // todas las polillas
	Silueta silueta; // va despues de box2d
	std::unique_ptr<Buho> buho; // tambien despues de box2d
	std::unique_ptr<Sapo> sapos[2]; // los sapos aparecen de a dos
	std::vector<Depredador *> activos; // los que estan en pantalla ahora
	const char * sonidoDepredador; // direccion OSC de su sonido
	bool ultimoFueBuho; // que tipo fue el ultimo depredador
	int repeticiones; // cuantos seguidos de ese tipo
	float segsSinDepredador; // cuenta regresiva hacia el proximo

	// --- opciones que cambio con el teclado
	bool showDebug; // V: vista de la camara IR
	bool showProfundidad; // B: vista de la profundidad de la Kinect
	bool showTextos; // T: textos y numeros de las vistas de camara
	bool pantallaCompleta; // F: true = fullscreen sin bordes
	int maximizarEn; // cuadros hasta maximizar

	// --- vistas de la camara IR
	ofTexture irTex;
	ofTexture profTex;
	ofPixels profPix;
	ofPixels irGris; // IR convertida a un canal
};
