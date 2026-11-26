/*
  Algoritmo Genético - Optimización del desempeño de un Ingeniero de Manufactura Aditiva
  Maximiza D(x, y) con 0 <= x, y <= 100

  Representación : cromosoma real [x, y]
  Aptitud        : D(x, y)
  Selección      : torneo de tamaño 3 + elitismo (2 mejores)
  Cruza          : BLX-alfa (alfa = 0.5), prob. 0.9
  Mutación       : gaussiana (sigma = 5), prob. 0.1 por gen, recorte a [0, 100]
  Terminación    : 100 generaciones o 25 generaciones sin mejora

  Funciona en Arduino UNO / Nano / Mega / ESP32.
  Abrir el Monitor Serie a 9600 baudios.
  Para ver la gráfica de convergencia: poner MODO_PLOTTER en 1 y usar el Serial Plotter.
*/

#include <math.h>

// ----------------- Parámetros del AG -----------------
#define TAM_POB     40      // tamaño de población (~800 bytes de RAM, cabe en un UNO)
#define MAX_GEN     100
#define P_CRUZA     0.9
#define P_MUT       0.1
#define SIGMA       5.0
#define ALFA        0.5
#define K_TORNEO    3
#define ELITE       2
#define PACIENCIA   25
#define LIM_INF     0.0
#define LIM_SUP     100.0

#define MODO_PLOTTER 0      // 0 = texto detallado, 1 = solo "max prom" para Serial Plotter
#define BAUDIOS     9600    // 9600 es lo mas estable en placas clon (CH340)
#define USAR_LED    0       // 1 = parpadear LED_BUILTIN (en ESP-01/ESP8266 puede ser el pin TX)
#define PIN_LED     LED_BUILTIN

// ----------------- Datos -----------------
float pob[TAM_POB][2];
float nueva[TAM_POB][2];
float apt[TAM_POB];

// ----------------- Función de desempeño -----------------
float D(float x, float y) {
  return 10.0 * exp(-((x - 20) * (x - 20) + (y - 30) * (y - 30)) / 150.0)
       + 14.0 * exp(-((x - 50) * (x - 50) + (y - 70) * (y - 70)) / 180.0)
       + 12.0 * exp(-((x - 80) * (x - 80) + (y - 25) * (y - 25)) / 120.0)
       +  9.0 * exp(-((x - 70) * (x - 70) + (y - 85) * (y - 85)) / 100.0)
       +  2.0 * sin(x / 8.0) * cos(y / 10.0);
}

// ----------------- Utilidades aleatorias -----------------
float aleatorio01() {                       // uniforme en [0, 1)
  return random(0, 10000) / 10000.0;
}

float uniforme(float a, float b) {
  return a + (b - a) * aleatorio01();
}

float gaussiana(float sigma) {              // Box-Muller
  float u1 = (random(1, 10000)) / 10000.0;  // evita log(0)
  float u2 = aleatorio01();
  return sigma * sqrt(-2.0 * log(u1)) * cos(2.0 * PI * u2);
}

float recortar(float v) {
  if (v < LIM_INF) return LIM_INF;
  if (v > LIM_SUP) return LIM_SUP;
  return v;
}

// ----------------- Operadores -----------------
void evaluar() {
  for (int i = 0; i < TAM_POB; i++) apt[i] = D(pob[i][0], pob[i][1]);
}

int torneo() {
  int mejor = random(0, TAM_POB);
  for (int k = 1; k < K_TORNEO; k++) {
    int r = random(0, TAM_POB);
    if (apt[r] > apt[mejor]) mejor = r;
  }
  return mejor;
}

void mutar(float *h) {
  for (int g = 0; g < 2; g++) {
    if (aleatorio01() < P_MUT) h[g] += gaussiana(SIGMA);
    h[g] = recortar(h[g]);
  }
}

// Copia en nueva[] los índices de los ELITE mejores
void elitismo() {
  bool usado[TAM_POB] = {false};
  for (int e = 0; e < ELITE; e++) {
    int m = -1;
    for (int i = 0; i < TAM_POB; i++)
      if (!usado[i] && (m < 0 || apt[i] > apt[m])) m = i;
    usado[m] = true;
    nueva[e][0] = pob[m][0];
    nueva[e][1] = pob[m][1];
  }
}

// ----------------- Algoritmo genético -----------------
void ejecutarAG() {
  // Población inicial
  for (int i = 0; i < TAM_POB; i++) {
    pob[i][0] = uniforme(LIM_INF, LIM_SUP);
    pob[i][1] = uniforme(LIM_INF, LIM_SUP);
  }
  evaluar();

  float mejorX = 0, mejorY = 0, mejorApt = -1e9;
  int sinMejora = 0, gen;

  for (gen = 0; gen <= MAX_GEN; gen++) {
    // Estadísticas
    float suma = 0; int im = 0;
    for (int i = 0; i < TAM_POB; i++) {
      suma += apt[i];
      if (apt[i] > apt[im]) im = i;
    }
    float prom = suma / TAM_POB;

    if (apt[im] > mejorApt + 1e-5) {
      mejorApt = apt[im]; mejorX = pob[im][0]; mejorY = pob[im][1];
      sinMejora = 0;
    } else if (gen > 0) {
      sinMejora++;
    }

#if MODO_PLOTTER
    Serial.print(F("Max:")); Serial.print(apt[im], 4);
    Serial.print(F(" Prom:")); Serial.println(prom, 4);
#else
    Serial.print(F("Gen ")); Serial.print(gen);
    Serial.print(F("\tMax = ")); Serial.print(apt[im], 4);
    Serial.print(F("\tProm = ")); Serial.print(prom, 4);
    Serial.print(F("\tx = ")); Serial.print(pob[im][0], 2);
    Serial.print(F("\ty = ")); Serial.println(pob[im][1], 2);
#endif

    if (sinMejora >= PACIENCIA || gen == MAX_GEN) break;

    // Nueva generación
    elitismo();
    int n = ELITE;
    while (n < TAM_POB) {
      int p1 = torneo(), p2 = torneo();
      float h1[2], h2[2];
      for (int g = 0; g < 2; g++) {
        if (aleatorio01() < P_CRUZA) {                     // BLX-alfa
          float cmin = min(pob[p1][g], pob[p2][g]);
          float cmax = max(pob[p1][g], pob[p2][g]);
          float I = cmax - cmin;
          h1[g] = uniforme(cmin - ALFA * I, cmax + ALFA * I);
          h2[g] = uniforme(cmin - ALFA * I, cmax + ALFA * I);
        } else {
          h1[g] = pob[p1][g];
          h2[g] = pob[p2][g];
        }
      }
      mutar(h1); mutar(h2);
      nueva[n][0] = h1[0]; nueva[n][1] = h1[1]; n++;
      if (n < TAM_POB) { nueva[n][0] = h2[0]; nueva[n][1] = h2[1]; n++; }
    }
    memcpy(pob, nueva, sizeof(pob));
    evaluar();

#if USAR_LED
    digitalWrite(PIN_LED, gen % 2);   // parpadeo mientras evoluciona
#endif
    yield();                          // evita reinicios por watchdog en ESP8266/ESP32
  }

#if !MODO_PLOTTER
  Serial.println(F("------------------------------------------"));
  Serial.print(F("Generaciones: ")); Serial.println(gen);
  Serial.print(F("Mejor solucion: x = ")); Serial.print(mejorX, 4);
  Serial.print(F("  y = ")); Serial.print(mejorY, 4);
  Serial.print(F("  D = ")); Serial.println(mejorApt, 4);
  Serial.println(F("Envia cualquier caracter para correr de nuevo."));
  Serial.println(F("------------------------------------------"));
#endif
#if USAR_LED
  digitalWrite(PIN_LED, HIGH);
#endif
}

// ----------------- Arduino -----------------
void setup() {
  Serial.begin(BAUDIOS);
  while (!Serial) { }                // espera el puerto en placas con USB nativo
#if USAR_LED
  pinMode(PIN_LED, OUTPUT);
#endif
  randomSeed(analogRead(A0));        // A0 desconectado = semilla aleatoria
  delay(1000);
#if !MODO_PLOTTER
  Serial.println();
  Serial.println(F("=== AG: Desempeno Ingeniero de Manufactura Aditiva ==="));
#endif
  ejecutarAG();
}

void loop() {
  if (Serial.available()) {
    while (Serial.available()) Serial.read();
    randomSeed(micros());
    ejecutarAG();
  }
}