#include <Arduino.h>
#include <esp_arduino_version.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

//Pines
const int PIN_SPEAKER = 41;   
const int PIN_SWITCH  = 42;   

const int PIN_DO  = 4;
const int PIN_RE  = 5;
const int PIN_MI  = 6;
const int PIN_FA  = 7;
const int PIN_SOL = 15;
const int PIN_LA  = 16;
const int PIN_SI  = 17;

//LCD
const int I2C_SDA = 8;
const int I2C_SCL = 9;
const int LCD_ADDR = 0x27;
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);

const char* TITULO = "Piano Maxwell";
String lcdLinea1Ant = "";   
String lcdLinea2Ant = "";

//PWM
const int PWM_RES   = 8;
const int PWM_CANAL = 0;

//Notas
#define SIL    0.0f
#define DO     261.63f
#define RE     293.66f
#define MI     329.63f
#define FA     349.23f
#define SOL    392.00f
#define LA     440.00f
#define SI     493.88f
#define SOL_B  (SOL / 2)    // Sol una octava abajo

//Cancion
struct Nota {
  float freq;
  int dur;
};

const Nota CANCION[] = {
  //Parte1
  {MI,2},{MI,2},{FA,2},{SOL,2},
  {SOL,2},{FA,2},{MI,2},{RE,2},
  {DO,2},{DO,2},{RE,2},{MI,2},
  {MI,3},{RE,1},{RE,4},
  //Parte2
  {MI,2},{MI,2},{FA,2},{SOL,2},
  {SOL,2},{FA,2},{MI,2},{RE,2},
  {DO,2},{DO,2},{RE,2},{MI,2},
  {RE,3},{DO,1},{DO,4},
  //Parte3
  {RE,2},{RE,2},{MI,2},{DO,2},
  {RE,2},{MI,1},{FA,1},{MI,2},{DO,2},
  {RE,2},{MI,1},{FA,1},{MI,2},{RE,2},
  {DO,2},{RE,2},{SOL_B,4},
  //Parte4
  {MI,2},{MI,2},{FA,2},{SOL,2},
  {SOL,2},{FA,2},{MI,2},{RE,2},
  {DO,2},{DO,2},{RE,2},{MI,2},
  {RE,3},{DO,1},{DO,4},
};
const int LARGO_CANCION = sizeof(CANCION) / sizeof(CANCION[0]);

const int BPM = 120;
const long MS_CORCHEA  = 60000 / BPM / 2;   
const long PAUSA_FINAL = 1500;              

//Estado
const int MODO_PLAYER       = 0;
const int MODO_PREPROGRAMADO = 1;
int modoActual;

float freqActual = -1;      

int idxNota = 0;
long tInicioNota = 0;
int notaSonando = 0;        

//Audio
void tocar(float f) {
  if (f == freqActual) return;
  freqActual = f;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(PIN_SPEAKER, (int)(f + 0.5f));   // f = 0 apaga el sonido
#else
  ledcWriteTone(PWM_CANAL, f);
#endif
}

void iniciarPWM() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttachChannel(PIN_SPEAKER, 1000, PWM_RES, PWM_CANAL);
#else
  ledcSetup(PWM_CANAL, 1000, PWM_RES);
  ledcAttachPin(PIN_SPEAKER, PWM_CANAL);
#endif
  tocar(SIL);
}

//LCD
void escribirLinea(int fila, const String& texto) {
  lcd.setCursor(0, fila);
  lcd.print("                ");
  lcd.setCursor(0, fila);
  lcd.print(texto);
}

//Evitar que pantalla parpade
void lcdMostrar(const String& l1, const String& l2) {
  if (l1 != lcdLinea1Ant) {
    escribirLinea(0, l1);
    lcdLinea1Ant = l1;
  }
  if (l2 != lcdLinea2Ant) {
    escribirLinea(1, l2);
    lcdLinea2Ant = l2;
  }
}

const char* nombreDeFrecuencia(float f) {
  if (f == DO)    return "Do";
  if (f == RE)    return "Re";
  if (f == MI)    return "Mi";
  if (f == FA)    return "Fa";
  if (f == SOL)   return "Sol";
  if (f == LA)    return "La";
  if (f == SI)    return "Si";
  if (f == SOL_B) return "Sol";
  return "--";
}

//Modo player
void sonarNota(float f, const char* nombre) {
  if (freqActual != f) {
    Serial.printf("Nota: %s (%.2f Hz)\n", nombre, f);
  }
  tocar(f);
  lcdMostrar(TITULO, "Player: " + String(nombre));
}

void actualizarPlayer() {

  if      (digitalRead(PIN_DO)  == HIGH) sonarNota(DO,  "Do");
  else if (digitalRead(PIN_RE)  == HIGH) sonarNota(RE,  "Re");
  else if (digitalRead(PIN_MI)  == HIGH) sonarNota(MI,  "Mi");
  else if (digitalRead(PIN_FA)  == HIGH) sonarNota(FA,  "Fa");
  else if (digitalRead(PIN_SOL) == HIGH) sonarNota(SOL, "Sol");
  else if (digitalRead(PIN_LA)  == HIGH) sonarNota(LA,  "La");
  else if (digitalRead(PIN_SI)  == HIGH) sonarNota(SI,  "Si");
  else {
    tocar(SIL);
    lcdMostrar(TITULO, "Player: --");
  }
}

//Modo cancion

void iniciarNotaCancion() {
  tocar(CANCION[idxNota].freq);
  lcdMostrar(TITULO, "Cancion: " + String(nombreDeFrecuencia(CANCION[idxNota].freq)));
  notaSonando = 1;
}

void reiniciarCancion() {
  idxNota = 0;
  tInicioNota = millis();
  iniciarNotaCancion();
}

void actualizarCancion() {
  long ahora = millis();
  
  if (idxNota >= LARGO_CANCION) {
    lcdMostrar(TITULO, "Cancion: --");
    if (ahora - tInicioNota >= PAUSA_FINAL) reiniciarCancion();
    return;
  }

  long durMs = CANCION[idxNota].dur * MS_CORCHEA;
  
  if (notaSonando == 1 && ahora - tInicioNota >= durMs * 9 / 10) {
    tocar(SIL);
    notaSonando = 0;
  }
  
  if (ahora - tInicioNota >= durMs) {
    idxNota++;
    tInicioNota = ahora;
    if (idxNota < LARGO_CANCION) iniciarNotaCancion();
  }
}

//Cambiar de modo

int leerSwitch() {
  if (digitalRead(PIN_SWITCH) == HIGH) return MODO_PLAYER;
  return MODO_PREPROGRAMADO;
}

void cambiarModo(int nuevo) {
  modoActual = nuevo;
  tocar(SIL);

  if (modoActual == MODO_PLAYER) {
    Serial.println(">> MODO PLAYER");
  } else {
    Serial.println(">> MODO PREPROGRAMADO");
    reiniciarCancion();
  }
}

void setup() {
  Serial.begin(115200);

  Wire.begin(I2C_SDA, I2C_SCL);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcdMostrar(TITULO, "Iniciando...");
  
  pinMode(PIN_DO,  INPUT);
  pinMode(PIN_RE,  INPUT);
  pinMode(PIN_MI,  INPUT);
  pinMode(PIN_FA,  INPUT);
  pinMode(PIN_SOL, INPUT);
  pinMode(PIN_LA,  INPUT);
  pinMode(PIN_SI,  INPUT);
  pinMode(PIN_SWITCH, INPUT);

  iniciarPWM();
  cambiarModo(leerSwitch());
}

void loop() {
  
  int lectura = leerSwitch();
  if (lectura != modoActual) {
    delay(30);
    if (leerSwitch() == lectura) cambiarModo(lectura);
  }

  if (modoActual == MODO_PLAYER) actualizarPlayer();
  else                           actualizarCancion();
}
