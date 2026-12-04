// ofApp.h incluye winsock2 antes que nada
#include "ofApp.h"
#include "ofMain.h"
#include <GLFW/glfw3.h> // para maximizar la ventana

int main() {
	// Modo ventana: 1280x720, con barra de titulo
	ofGLWindowSettings settings;
	settings.setSize(1280, 720);
	settings.windowMode = OF_WINDOW;
	auto window = ofCreateWindow(settings);

	// La maximizo: ocupa toda la pantalla
	auto glfwWin = std::dynamic_pointer_cast<ofAppGLFWWindow>(window);
	if (glfwWin) glfwMaximizeWindow(glfwWin->getGLFWWindow());

	// Aplicacion y bucle principal
	ofRunApp(window, std::make_shared<ofApp>());
	ofRunMainLoop();
}
