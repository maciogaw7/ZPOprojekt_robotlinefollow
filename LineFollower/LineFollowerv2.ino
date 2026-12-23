#define L_PWM 5
#define L_DIR 4
#define R_PWM 6
#define R_DIR 9
#define PWM_MAX 165

#define L_CZUJNIK A1
#define R_CZUJNIK A0
#define BUZZER 10
#define LED 13

// Kierunki silnikow - odwrocone
#define ODWROC_L true
#define ODWROC_R false

// Kalibracja czujnikow
#define BIALY_L 578
#define CZARNY_L 794

#define BIALY_R 615
#define CZARNY_R 866

#define GRANICA 50
#define HISTEREZA 5
#define LICZBA_POMIAROW 5

// Parametry jazdy
#define PREDKOSC 25
#define MIN_PREDKOSC 17

#define KOMPENSACJA_L 0
#define KOMPENSACJA_R 0

// Parametry regulatora
#define KP 0.20
#define KOREKTA_MIN 5

// true - diagnostyka
// false - jazda
#define TRYB_TESTOWY false


// ========================================
// KLASA SILNIK
// ========================================

class Silnik {
private:
    int pinPWM;
    int pinDIR;
    int predkosc;
    int kompensacja;
    bool odwrocony;

public:
    Silnik(int pwm, int dir, bool odw, int komp)
        : pinPWM(pwm),
          pinDIR(dir),
          predkosc(0),
          kompensacja(komp),
          odwrocony(odw) {}

    void inicjalizuj() {
        pinMode(pinPWM, OUTPUT);
        pinMode(pinDIR, OUTPUT);
        zatrzymaj();
    }

    void ustawPredkosc(int wartosc) {
        if (wartosc <= 0) {
            zatrzymaj();
            return;
        }

        predkosc = constrain(
            wartosc + kompensacja, 0, 100
        );

        int pwm = map(
            predkosc, 0, 100, 0, PWM_MAX
        );

        digitalWrite(
            pinDIR, odwrocony ? HIGH : LOW
        );

        analogWrite(pinPWM, pwm);
    }

    void zatrzymaj() {
        analogWrite(pinPWM, 0);
        predkosc = 0;
    }

    int pobierzPredkosc() const {
        return predkosc;
    }
};


// ========================================
// KLASA CZUJNIK LINII
// ========================================

class CzujnikLinii {
private:
    int pin;
    int bialy;
    int czarny;
    bool wykrytoLinie;

public:
    CzujnikLinii(int pinCzujnika, int b, int c)
        : pin(pinCzujnika),
          bialy(b),
          czarny(c),
          wykrytoLinie(false) {}

    void inicjalizuj() {
        pinMode(pin, INPUT);
    }

    int odczytaj() {
        long suma = 0;

        for (int i = 0; i < LICZBA_POMIAROW; i++) {
            suma += analogRead(pin);
        }

        return suma / LICZBA_POMIAROW;
    }

    int normalizuj(int wartosc) {
        if (czarny == bialy) {
            return 0;
        }

        long wynik = map(
            wartosc, bialy, czarny, 0, 100
        );

        return constrain(wynik, 0, 100);
    }

    bool wykrywaLinie(int wartosc) {
        if (wartosc > GRANICA + HISTEREZA) {
            wykrytoLinie = true;
        }
        else if (wartosc < GRANICA - HISTEREZA) {
            wykrytoLinie = false;
        }

        return wykrytoLinie;
    }
};


// ========================================
// KLASA REGULATOR P
// ========================================

class RegulatorP {
private:
    float wzmocnienie;

public:
    RegulatorP(float kp)
        : wzmocnienie(kp) {}

    int obliczKorekte(int lewy, int prawy) {
        int blad = lewy - prawy;

        int korekta = wzmocnienie * abs(blad);

        return constrain(
            korekta,
            KOREKTA_MIN,
            PREDKOSC - MIN_PREDKOSC
        );
    }
};


// ========================================
// KLASA ROBOT
// ========================================

class Robot {
private:
    Silnik lewySilnik;
    Silnik prawySilnik;

    CzujnikLinii lewyCzujnik;
    CzujnikLinii prawyCzujnik;

    RegulatorP regulator;

    int odczytL;
    int odczytR;

    int wartoscL;
    int wartoscR;

    bool lewy;
    bool prawy;

    int korekta;
    int predkoscL;
    int predkoscR;

    const char* stan;

    void odczytajCzujniki() {
        odczytL = lewyCzujnik.odczytaj();
        odczytR = prawyCzujnik.odczytaj();

        wartoscL = lewyCzujnik.normalizuj(odczytL);
        wartoscR = prawyCzujnik.normalizuj(odczytR);

        lewy = lewyCzujnik.wykrywaLinie(wartoscL);
        prawy = prawyCzujnik.wykrywaLinie(wartoscR);
    }

    void obliczSterowanie() {
        korekta = 0;
        predkoscL = 0;
        predkoscR = 0;

        // Oba czujniki na czarnym
        if (lewy && prawy) {
            predkoscL = PREDKOSC;
            predkoscR = PREDKOSC;

            stan = "PROSTO";
        }

        // Lewy czarny, prawy bialy
        else if (lewy && !prawy) {
            korekta = regulator.obliczKorekte(
                wartoscL, wartoscR
            );

            predkoscL = PREDKOSC - korekta;
            predkoscR = PREDKOSC;

            stan = "LEWO";
        }

        // Lewy bialy, prawy czarny
        else if (!lewy && prawy) {
            korekta = regulator.obliczKorekte(
                wartoscL, wartoscR
            );

            predkoscL = PREDKOSC;
            predkoscR = PREDKOSC - korekta;

            stan = "PRAWO";
        }

        // Oba czujniki na bialym
        else {
            predkoscL = 0;
            predkoscR = 0;

            stan = "STOP - ZGUBIONA LINIA";
        }
    }

public:
    Robot()
        : lewySilnik(
              L_PWM, L_DIR, ODWROC_L, KOMPENSACJA_L
          ),
          prawySilnik(
              R_PWM, R_DIR, ODWROC_R, KOMPENSACJA_R
          ),
          lewyCzujnik(
              L_CZUJNIK, BIALY_L, CZARNY_L
          ),
          prawyCzujnik(
              R_CZUJNIK, BIALY_R, CZARNY_R
          ),
          regulator(KP),
          odczytL(0),
          odczytR(0),
          wartoscL(0),
          wartoscR(0),
          lewy(false),
          prawy(false),
          korekta(0),
          predkoscL(0),
          predkoscR(0),
          stan("STOP") {}

    void inicjalizuj() {
        lewySilnik.inicjalizuj();
        prawySilnik.inicjalizuj();

        lewyCzujnik.inicjalizuj();
        prawyCzujnik.inicjalizuj();

        pinMode(BUZZER, OUTPUT);
        pinMode(LED, OUTPUT);

        digitalWrite(BUZZER, LOW);
        digitalWrite(LED, LOW);
    }

    void zatrzymaj() {
        lewySilnik.zatrzymaj();
        prawySilnik.zatrzymaj();
    }

    void aktualizuj() {
        odczytajCzujniki();
        obliczSterowanie();

        digitalWrite(BUZZER, LOW);
        digitalWrite(LED, lewy && prawy);

        lewySilnik.ustawPredkosc(predkoscL);
        prawySilnik.ustawPredkosc(predkoscR);
    }

    void diagnostyka() {
        zatrzymaj();

        odczytajCzujniki();
        obliczSterowanie();

        digitalWrite(BUZZER, LOW);
        digitalWrite(LED, lewy && prawy);

        Serial.print("Lewy: ");
        Serial.print(odczytL);

        Serial.print(" | Prawy: ");
        Serial.print(odczytR);

        Serial.print(" | L: ");
        Serial.print(wartoscL);
        Serial.print("%");

        Serial.print(" | R: ");
        Serial.print(wartoscR);
        Serial.print("%");

        Serial.print(" | Linia L: ");
        Serial.print(lewy);

        Serial.print(" | Linia R: ");
        Serial.print(prawy);

        Serial.print(" | Korekta: ");
        Serial.print(korekta);

        Serial.print(" | Silnik L: ");
        Serial.print(predkoscL);
        Serial.print("%");

        Serial.print(" | Silnik R: ");
        Serial.print(predkoscR);
        Serial.print("%");

        Serial.print(" | Stan: ");
        Serial.println(stan);
    }
};


// ========================================
// PROGRAM GLOWNY
// ========================================

Robot robot;

void setup() {
    Serial.begin(9600);

    robot.inicjalizuj();

    Serial.println("LineFollower v0.3.2");
}

void loop() {
    if (TRYB_TESTOWY) {
        robot.diagnostyka();
        delay(250);
    }
    else {
        robot.aktualizuj();
        delay(5);
    }
}
