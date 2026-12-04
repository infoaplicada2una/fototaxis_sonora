#include "Polilla.h"

static const float VEL_MAX_MPS = 16.0f; // tope de velocidad en m/s

//=========================================================================
Polilla::Polilla(ofxBox2d & box2d, float x, float y, int tipo) {
	m_tipo = tipo;
	m_comida = false;
	m_lampOrbita = -1;
	m_parcial = 2;
	m_lampSonido = 0;
	m_ultimaLampara = -1;
	m_slot = -1;
	m_tSlot = 0;
	m_noPosarHasta = 0;
	m_posada = false;
	m_umbralPosada = ofRandom(1.0f);
	m_tSalida = -1000;
	m_orbitaHasta = 0;
	m_bloqueadaHasta[0] = -1000; // al principio no esta bloqueada para ninguna
	m_bloqueadaHasta[1] = -1000;
	m_ganancia = 0;
	m_vozAbierta = false;

	// --- Rasgos de cada tipo
	if (tipo == 0) {
		m_tamano = 28 * ofRandom(0.9, 1.1);
		m_rapidezCrucero = 3.8 * ofRandom(0.85, 1.15); // m/s
	} else {
		m_tamano = 15.5 * ofRandom(0.9, 1.1);
		m_rapidezCrucero = 6.4 * ofRandom(0.85, 1.15); // m/s
	}

	m_afinidad = ofRandom(0.8, 1.2); // algunas tienen mas ganas de luz que otras
	m_frecuenciaAleteo = 0.8; // igual de rapido para todas
	m_tiempoRuido = ofRandom(1000); // asi no se mueven todas sincronizadas
	m_faseAleteo = ofRandom(TWO_PI);
	m_cercania = 0;

	// --- Cuerpo fisico
	float radio = m_tamano * 0.35;

	// setPhysics( densidad, elasticidad, friccion )
	setPhysics(1.0, 0.5, 0.0);

	// Antes del setup() va al bodyDef
	setAngularDamping(8.0);

	setup(box2d.getWorld(), x, y, radio);

	// "Bala" de box2d: la colision continua la revisa tambien entre un paso
	body->SetBullet(true);

	// Empieza con una velocidad y una orientacion al azar
	setVelocity(ofRandom(-2, 2), ofRandom(-2, 2));
	setRotation(ofRandom(-180, 180));

	// Las polillas vuelan unas sobre otras, asi que no deben chocar entre ellas
	b2Filter filtro;
	filtro.groupIndex = -1;
	setFilterData(filtro);

	// Guardo en el cuerpo de box2d un puntero a la propia polilla
	setData(this);

	// La estela arranca con todas las posiciones en el mismo lugar
	for (int i = 0; i < LARGO_ESTELA; i++) {
		m_estela[i] = getPosition();
	}
}

//=========================================================================
Polilla::~Polilla() {
}

//=========================================================================
// Atraccion hacia un punto
void Polilla::atraerHacia(glm::vec2 atractor, float intensidad) {
	glm::vec2 direccion = atractor - getPosition();
	float distancia = glm::length(direccion);
	if (distancia < 0.001) return; // justo encima: no hay direccion
	direccion /= distancia; // largo 1

	float cerca = ofMap(distancia, 0, 250, 1.5, 1.0, true); // 1.5 pegada a la luz
	float lejos = ofMap(distancia, 200, 600, 1.0, 0.1, true); // 1.0 hasta 200 px, 0.1 desde 600 px
	float magnitud = intensidad * 0.003 * m_afinidad * cerca * lejos;

	addForce(direccion * magnitud, 1.0);
}

//=========================================================================
// Arrastre: fuerza contraria a la velocidad
void Polilla::aplicarArrastre(float coeficiente) {
	glm::vec2 velocidad = getVelocity(); // en m/s
	float rapidez = glm::length(velocidad);
	if (rapidez == 0) return;

	float area = m_tamano / 15.0;
	glm::vec2 arrastre = -(velocidad / rapidez) * rapidez * rapidez * coeficiente * area;
	addForce(arrastre, 1.0);
}

//=========================================================================
// Impulso de las alas
void Polilla::aplicarImpulso(float coeficiente, float actividad) {
	glm::vec2 velocidad = getVelocity();
	glm::vec2 direccion;
	if (glm::length(velocidad) > 0.1) {
		direccion = glm::normalize(velocidad);
	} else {
		// si esta casi quieta, empuja hacia donde esta mirando
		float angulo = ofDegToRad(getRotation());
		direccion = glm::vec2(cos(angulo), sin(angulo));
	}

	float area = m_tamano / 15.0;
	float rapidez = m_rapidezCrucero * actividad;
	addForce(direccion * coeficiente * area * rapidez * rapidez, 1.0);
}

//=========================================================================
// Ruido de Perlin como fuerza
void Polilla::aplicarRuido(float intensidad) {
	m_tiempoRuido += 0.03; // velocidad del ruido

	// capa lenta
	float fx = ofSignedNoise(m_tiempoRuido, 100.0);
	float fy = ofSignedNoise(m_tiempoRuido, 200.0);

	// capa rapida (4 veces mas veloz y con menos peso)
	float fx2 = ofSignedNoise(m_tiempoRuido * 4, 400.0) * 0.5;
	float fy2 = ofSignedNoise(m_tiempoRuido * 4, 500.0) * 0.5;

	addForce(glm::vec2(fx + fx2, fy + fy2) * intensidad, 1.0);
}

//=========================================================================
// Ondulacion: ruido de Perlin de costado
void Polilla::aplicarOndulacion(float intensidad) {
	glm::vec2 velocidad = getVelocity();
	if (glm::length(velocidad) == 0) return;

	glm::vec2 costado = glm::normalize(glm::vec2(-velocidad.y, velocidad.x)); // la velocidad girada 90 grados
	float desvio = ofSignedNoise(m_tiempoRuido * 4, 600.0); // entre -1 y 1: a un lado o al otro

	addForce(costado * desvio * intensidad, 1.0);
}

//=========================================================================
void Polilla::update() {
	if (m_comida) return;

	// --- Aleteo: siempre a la misma velocidad, vuele rapido o lento
	m_faseAleteo += m_frecuenciaAleteo;
	if (m_faseAleteo > TWO_PI) m_faseAleteo -= TWO_PI;

	if (m_posada) return; // quieta sobre la silueta

	// Tope de velocidad: mas rapido
	b2Vec2 v = body->GetLinearVelocity();
	float rapidez = v.Length();
	if (rapidez > VEL_MAX_MPS) body->SetLinearVelocity((VEL_MAX_MPS / rapidez) * v);

	// --- Rotacion
	glm::vec2 velocidad = getVelocity();
	if (glm::length(velocidad) > 0.1) {
		float objetivo = atan2(velocidad.y, velocidad.x);
		float angulo = ofDegToRad(getRotation());
		float diferencia = objetivo - angulo;
		while (diferencia > PI)
			diferencia -= TWO_PI; // para que gire por el camino corto
		while (diferencia < -PI)
			diferencia += TWO_PI;

		body->ApplyTorque(body->GetInertia() * 30.0 * diferencia, true);
	}

	// --- Estela: corre todas las posiciones un lugar y guarda la actual al final
	for (int i = 0; i < LARGO_ESTELA - 1; i++) {
		m_estela[i] = m_estela[i + 1];
	}
	m_estela[LARGO_ESTELA - 1] = getPosition();
}

//=========================================================================
// Polvito que va dejando atras
void Polilla::dibujarEstela(float brillo, float opacidad) {
	if (m_comida) return;
	if (m_posada) return; // quieta: no deja polvito
	for (int i = 0; i < LARGO_ESTELA; i++) {
		float t = i / (float)(LARGO_ESTELA - 1); // 0 = la mas vieja, 1 = la mas nueva
		float alpha = 70 * t * (0.4 + 0.6 * m_cercania * brillo) * opacidad;
		ofSetColor(200, 200, 230, alpha);
		ofDrawCircle(m_estela[i].x, m_estela[i].y, 1 + m_tamano * 0.06 * t);
	}
}

//=========================================================================
// Dibujo de la polilla
void Polilla::dibujar(float brillo, float opacidad) {
	if (m_comida) return;
	// color: gris azulado lejos de la luz -> crema dorado cerca
	float t = m_cercania * brillo;
	int r = ofLerp(95, 255, t);
	int g = ofLerp(105, 228, t);
	int b = ofLerp(140, 170, t);

	// las alas se abren y cierran con un seno
	float alaAlto = m_posada ? m_tamano * (0.25 + 0.12 * fabs(sin(m_faseAleteo * 0.2))) // posada: casi con las alas plegadas
							 : m_tamano * (0.25 + 0.75 * fabs(sin(m_faseAleteo)));

	ofPushMatrix();
	ofTranslate(getPosition().x, getPosition().y);
	ofRotateDeg(getRotation());

	// alas delanteras
	ofSetColor(r, g, b, 170 * opacidad);
	ofDrawTriangle(m_tamano * 0.35, 0, -m_tamano * 0.2, -alaAlto, -m_tamano * 0.55, 0);
	ofDrawTriangle(m_tamano * 0.35, 0, -m_tamano * 0.2, alaAlto, -m_tamano * 0.55, 0);

	// alas traseras
	ofSetColor(r * 0.7, g * 0.7, b * 0.85, 150 * opacidad);
	ofDrawTriangle(-m_tamano * 0.1, 0, -m_tamano * 0.55, -alaAlto * 0.65, -m_tamano * 0.85, 0);
	ofDrawTriangle(-m_tamano * 0.1, 0, -m_tamano * 0.55, alaAlto * 0.65, -m_tamano * 0.85, 0);

	// cuerpo
	ofSetColor(ofClamp(r + 40, 0, 255), ofClamp(g + 40, 0, 255), ofClamp(b + 40, 0, 255), 255 * opacidad);
	ofDrawTriangle(m_tamano * 0.5, 0, -m_tamano * 0.15, -m_tamano * 0.09, -m_tamano * 0.15, m_tamano * 0.09);
	ofDrawTriangle(-m_tamano * 0.15, -m_tamano * 0.09, -m_tamano * 0.15, m_tamano * 0.09, -m_tamano * 0.7, 0);

	ofPopMatrix();
}

//=========================================================================
void Polilla::setCercania(float cercania) { m_cercania = cercania; }

//=========================================================================
int Polilla::getTipo() const { return m_tipo; }

//=========================================================================
bool Polilla::getEnOrbita() const { return m_lampOrbita >= 0; }

//=========================================================================
int Polilla::getLampOrbita() const { return m_lampOrbita; }

//=========================================================================
int Polilla::getParcial() const { return m_parcial; }

//=========================================================================
// Empieza a orbitar una lampara
void Polilla::entrarEnOrbita(int lampara, int parcial, float ahora) {
	bool continua = (lampara == m_ultimaLampara) && (ahora - m_tSalida < GRACIA_ORBITA_SEGS);
	if (!continua) {
		m_orbitaHasta = ahora + ofRandom(ORBITA_MIN_SEGS, ORBITA_MAX_SEGS);
	}
	m_lampOrbita = lampara;
	m_ultimaLampara = lampara;
	m_lampSonido = lampara;
	m_parcial = parcial;
}

//=========================================================================
// Deja de orbitar sin castigo
void Polilla::salirDeOrbita(float ahora) {
	if (m_lampOrbita < 0) return;
	m_tSalida = ahora;
	m_lampOrbita = -1;
}

//=========================================================================
bool Polilla::tiempoCumplido(float ahora) const {
	return m_lampOrbita >= 0 && ahora >= m_orbitaHasta;
}

//=========================================================================
// Se le cumplio el tiempo: sale y queda en cooldown
void Polilla::expulsar(float ahora) {
	if (m_lampOrbita < 0) return;
	m_bloqueadaHasta[m_lampOrbita] = ahora + ofRandom(COOLDOWN_MIN_SEGS, COOLDOWN_MAX_SEGS);
	m_lampOrbita = -1;
	m_ultimaLampara = -1; // sin gracia: la cuenta termino
}

//=========================================================================
bool Polilla::estaBloqueada(int lampara, float ahora) const {
	return lampara >= 0 && lampara < 2 && ahora < m_bloqueadaHasta[lampara];
}

//=========================================================================
int Polilla::getLampSonido() const { return m_lampSonido; }

//=========================================================================
float Polilla::getGanancia() const { return m_ganancia; }

//=========================================================================
// Ganancia del parcial suavizada (1 en orbita, 0 fuera)
void Polilla::suavizarGanancia() {
	float objetivo = (m_lampOrbita >= 0) ? 1.0f : 0.0f;
	m_ganancia += (objetivo - m_ganancia) * 0.1f;
	if (objetivo == 0.0f && m_ganancia < 0.002f) m_ganancia = 0.0f;
}

//=========================================================================
bool Polilla::getVozAbierta() const { return m_vozAbierta; }

//=========================================================================
void Polilla::setVozAbierta(bool abierta) { m_vozAbierta = abierta; }

//=========================================================================
// Vuela hacia un punto frenando al llegar
void Polilla::volarHacia(glm::vec2 destino) {
	glm::vec2 direccion = destino - getPosition();
	float distancia = glm::length(direccion);
	if (distancia < 0.001) return;
	glm::vec2 deseada = direccion / distancia * std::min((float)m_rapidezCrucero, distancia / 25.0f); // m/s
	addForce((deseada - getVelocity()) * (float)body->GetMass() * 8.0f, 1.0); // 8 = que tan rapido corrige
}

//=========================================================================
int Polilla::getSlot() const { return m_slot; }

//=========================================================================
void Polilla::setSlot(int slot) {
	m_slot = slot;
	if (slot >= 0) m_tSlot = ofGetElapsedTimef();
}

//=========================================================================
float Polilla::getTSlot() const { return m_tSlot; }

//=========================================================================
float Polilla::getNoPosarHasta() const { return m_noPosarHasta; }

//=========================================================================
void Polilla::setNoPosarHasta(float hasta) { m_noPosarHasta = hasta; }

//=========================================================================
float Polilla::getUmbralPosada() const { return m_umbralPosada; }

//=========================================================================
bool Polilla::estaPosada() const { return m_posada; }

//=========================================================================
// Se posa: la llevo a su lugar, la freno y vuelvo su cuerpo ESTATICO
void Polilla::posar(glm::vec2 punto) {
	if (m_posada) return;
	setPosition(punto.x, punto.y);
	body->SetLinearVelocity(b2Vec2(0, 0));
	body->SetAngularVelocity(0);
	body->SetType(b2_staticBody);
	m_posada = true;
}

//=========================================================================
// Despega: el cuerpo vuelve a ser dinamico y sale con un empujoncito al azar
void Polilla::despegar() {
	if (!m_posada) return;
	body->SetType(b2_dynamicBody);
	body->SetAwake(true);
	setVelocity(ofRandom(-2, 2), ofRandom(-2, 2));
	m_posada = false;
}

//=========================================================================
// La atrapo un depredador
void Polilla::comer() {
	if (m_comida) return;
	salirDeOrbita(ofGetElapsedTimef());
	despegar();
	m_slot = -1;
	m_comida = true;
	body->SetActive(false);
}

//=========================================================================
// Vuelve a la obra: cuerpo activo, en ese lugar, libre de cooldowns
void Polilla::revivir(float x, float y) {
	m_comida = false;
	body->SetActive(true);
	setPosition(x, y);
	setVelocity(ofRandom(-2, 2), ofRandom(-2, 2));
	m_slot = -1;
	m_noPosarHasta = 0;
	m_ultimaLampara = -1;
	m_bloqueadaHasta[0] = -1000;
	m_bloqueadaHasta[1] = -1000;
	for (int i = 0; i < LARGO_ESTELA; i++)
		m_estela[i] = glm::vec2(x, y); // sin estela vieja
}
