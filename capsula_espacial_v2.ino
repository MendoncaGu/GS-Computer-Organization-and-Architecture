// ============================================================
//  SISTEMA IoT — MONITORAMENTO DE CÁPSULA ESPACIAL
//  FIAP — Global Solution 2026 | Ciência da Computação
// ============================================================
//  Componentes utilizados:
//    - Arduino UNO
//    - Sensor TMP36      (temperatura)          → pino A0
//    - Sensor LDR        (luminosidade)          → pino A1
//    - Sensor FSR        (pressão/impacto)       → pino A2
//    - LCD 16x2 paralelo (display)               → pinos D7,D8,D9,D10,D11,D12
//    - Buzzer            (alertas sonoros)        → pino D6
// ============================================================

// ── Bibliotecas ─────────────────────────────────────────────
#include <LiquidCrystal.h>   // LCD paralelo (já nativa no Arduino IDE)

// ── Definições de pinos ─────────────────────────────────────
#define TMP_PIN     A0   // Sensor de temperatura TMP36
#define LDR_PIN     A1   // Sensor de luminosidade LDR
#define FSR_PIN     A2   // Sensor de força/pressão (simula vibração)
#define BUZZER_PIN   6   // Buzzer para alertas sonoros

// ── Inicialização do LCD paralelo ───────────────────────────
// LiquidCrystal(RS, EN, D4, D5, D6, D7)
LiquidCrystal lcd(7, 8, 9, 10, 11, 12);

// ── Limiares de alerta ───────────────────────────────────────
#define TEMP_MAX     40.0   // °C — acima: alerta de calor
#define TEMP_MIN      5.0   // °C — abaixo: alerta de frio
#define LUZ_MIN      80     // ADC — abaixo: escuridão
#define LUZ_MAX     900     // ADC — acima: luz intensa
#define FSR_LIMITE  600     // ADC — acima: impacto/pressão detectado

// ── Variáveis globais ────────────────────────────────────────
float temperatura  = 0.0;
int   luzBruta     = 0;
int   fsrBruto     = 0;

// Controle de página do LCD (alterna automaticamente)
byte  paginaLCD    = 0;
unsigned long ultimaTrocaLCD = 0;
const unsigned long INTERVALO_LCD = 3000; // ms

// Controle do buzzer (não bloqueia o loop)
unsigned long tempoBuzzer   = 0;
bool          buzzerAtivo   = false;

// Caractere customizado: foguete
byte charRocket[8] = {
  0b00100,
  0b01110,
  0b11111,
  0b11111,
  0b01110,
  0b00100,
  0b01010,
  0b10001
};

// ============================================================
//  CONVERTE LEITURA DO TMP36 PARA GRAUS CELSIUS
//  TMP36: Vout = 10mV/°C + 500mV offset
//  Com Arduino 5V: tensão = (ADC * 5.0) / 1024
// ============================================================
float lerTemperatura() {
  int raw = analogRead(TMP_PIN);
  float tensao = (raw * 5.0) / 1024.0;       // Converte ADC → Volts
  float temp   = (tensao - 0.5) * 100.0;     // Converte Volts → °C
  return temp;
}

// ============================================================
//  CONVERTE LEITURA DO LDR PARA PERCENTUAL (0–100%)
// ============================================================
int luzParaPorcentagem(int valorADC) {
  return map(valorADC, 0, 1023, 0, 100);
}

// ============================================================
//  CONVERTE LEITURA DO FSR PARA NÍVEL DE PRESSÃO (0–100%)
// ============================================================
int fsrParaPorcentagem(int valorADC) {
  return map(valorADC, 0, 1023, 0, 100);
}

// ============================================================
//  ACIONA BUZZER POR UM TEMPO SEM TRAVAR O LOOP
// ============================================================
void acionarBuzzer(int frequencia, int duracao_ms) {
  tone(BUZZER_PIN, frequencia);
  tempoBuzzer = millis() + duracao_ms;
  buzzerAtivo = true;
}

void gerenciarBuzzer() {
  if (buzzerAtivo && millis() >= tempoBuzzer) {
    noTone(BUZZER_PIN);
    buzzerAtivo = false;
  }
}

// ============================================================
//  VERIFICA ALERTAS — EXIBE NO LCD E ACIONA BUZZER
// ============================================================
void verificarAlertas() {
  bool alerta = false;

  if (temperatura > TEMP_MAX) {
    Serial.println("[ALERTA] Temperatura ALTA: " + String(temperatura, 1) + " C");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("! TEMP ALTA  !");
    lcd.setCursor(0, 1);
    lcd.print(String(temperatura, 1) + (char)223 + "C > " + String((int)TEMP_MAX) + (char)223 + "C");
    acionarBuzzer(880, 500);
    alerta = true;
  }

  if (temperatura < TEMP_MIN) {
    Serial.println("[ALERTA] Temperatura BAIXA: " + String(temperatura, 1) + " C");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("! TEMP BAIXA !");
    lcd.setCursor(0, 1);
    lcd.print(String(temperatura, 1) + (char)223 + "C < " + String((int)TEMP_MIN) + (char)223 + "C");
    acionarBuzzer(440, 500);
    alerta = true;
  }

  if (luzBruta < LUZ_MIN) {
    Serial.println("[ALERTA] Luminosidade BAIXA — escuridao detectada");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("! LUZ BAIXA  !");
    lcd.setCursor(0, 1);
    lcd.print("Luz: " + String(luzParaPorcentagem(luzBruta)) + "%");
    acionarBuzzer(660, 300);
    alerta = true;
  }

  if (fsrBruto > FSR_LIMITE) {
    Serial.println("[ALERTA] IMPACTO/PRESSAO detectado: " + String(fsrBruto));
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("! IMPACTO    !");
    lcd.setCursor(0, 1);
    lcd.print("Pressao: " + String(fsrParaPorcentagem(fsrBruto)) + "%");
    acionarBuzzer(1000, 800);
    alerta = true;
  }

  if (alerta) {
    delay(1500); // Mantém o alerta visível por 1,5s
  } else {
    Serial.println("[STATUS] Sistemas normais.");
  }
}

// ============================================================
//  ATUALIZA LCD — ALTERNA ENTRE 3 PÁGINAS
//  Página 0: Temperatura
//  Página 1: Luminosidade
//  Página 2: Pressão / Impacto
// ============================================================
void atualizarLCD() {
  unsigned long agora = millis();
  if (agora - ultimaTrocaLCD < INTERVALO_LCD) return;
  ultimaTrocaLCD = agora;

  lcd.clear();

  if (paginaLCD == 0) {
    lcd.setCursor(0, 0);
    lcd.write(0); // Ícone foguete
    lcd.print(" TEMPERATURA");
    lcd.setCursor(0, 1);
    lcd.print("  ");
    lcd.print(temperatura, 1);
    lcd.print((char)223); // Símbolo °
    lcd.print("C");

  } else if (paginaLCD == 1) {
    int luzPct = luzParaPorcentagem(luzBruta);
    lcd.setCursor(0, 0);
    lcd.write(0);
    lcd.print(" LUMINOSIDADE");
    lcd.setCursor(0, 1);
    lcd.print("  ");
    lcd.print(luzPct);
    lcd.print("% - ");
    if      (luzPct < 20)  lcd.print("ESCURO");
    else if (luzPct < 60)  lcd.print("PARCIAL");
    else                   lcd.print("CLARO");

  } else {
    int fsrPct = fsrParaPorcentagem(fsrBruto);
    lcd.setCursor(0, 0);
    lcd.write(0);
    lcd.print(" PRESSAO");
    lcd.setCursor(0, 1);
    lcd.print("  ");
    lcd.print(fsrPct);
    lcd.print("% - ");
    if      (fsrPct < 10)  lcd.print("NORMAL");
    else if (fsrPct < 50)  lcd.print("MODERADO");
    else                   lcd.print("IMPACTO!");
  }

  paginaLCD = (paginaLCD + 1) % 3;
}

// ============================================================
//  IMPRIME TELEMETRIA NO MONITOR SERIAL
// ============================================================
void imprimirSerial() {
  Serial.println("======================================");
  Serial.println("  TELEMETRIA — CAPSULA ESPACIAL IoT  ");
  Serial.println("======================================");
  Serial.print("  Temperatura : "); Serial.print(temperatura, 1); Serial.println(" C");
  Serial.print("  Luminosidade: "); Serial.print(luzParaPorcentagem(luzBruta)); Serial.println(" %");
  Serial.print("  Pressao/FSR : "); Serial.print(fsrParaPorcentagem(fsrBruto)); Serial.println(" %");
  Serial.println("--------------------------------------");
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
  Serial.begin(9600);
  Serial.println("Iniciando sistema IoT - Capsula Espacial...");

  // Inicializa o LCD (colunas, linhas)
  lcd.begin(16, 2);
  lcd.createChar(0, charRocket);

  // Configura buzzer
  pinMode(BUZZER_PIN, OUTPUT);

  // Tela de splash
  lcd.setCursor(0, 0);
  lcd.print(" CAPSULA  IoT   ");
  lcd.setCursor(0, 1);
  lcd.print("  Iniciando...  ");
  delay(2000);
  lcd.clear();

  Serial.println("Sistema pronto!");
}

// ============================================================
//  LOOP PRINCIPAL
// ============================================================
void loop() {
  // 1. Leitura dos sensores
  temperatura = lerTemperatura();
  luzBruta    = analogRead(LDR_PIN);
  fsrBruto    = analogRead(FSR_PIN);

  // 2. Telemetria no Serial
  imprimirSerial();

  // 3. Verifica e exibe alertas
  verificarAlertas();

  // 4. Atualiza display (só troca se passou o intervalo)
  atualizarLCD();

  // 5. Gerencia buzzer sem travar
  gerenciarBuzzer();

  // 6. Aguarda
  delay(1000);
}
