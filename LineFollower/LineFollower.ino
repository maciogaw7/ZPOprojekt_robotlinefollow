#define L_PWM 5
#define L_DIR 4
#define R_PWM 6
#define R_DIR 9
#define PWM_MAX 165

#define L_CZUJNIK A1
#define R_CZUJNIK A0
#define BUZZER 10
#define LED 13

#define GRANICA_L 984
#define GRANICA_R 999
#define HISTEREZA 5
#define LICZBA_POMIAROW 5

#define PREDKOSC 30
#define MIN_PREDKOSC 20
#define KP 0.4

#define CZAS_KOREKTY 200
#define TRYB_TESTOWY false

class Silnik {
private:
    int pinPWM;
    int pinDIR;
    int predkosc;
    bool odwrocony;

public:
    Silnik(int pwm, int dir, bool odw = false)
        : pinPWM(pwm), pinDIR(dir),
          predkosc(0), odwrocony(odw) {}

    void inicjalizuj() {
        pinMode(pinPWM, OUTPUT);
        pinMode(pinDIR, OUTPUT);
        zatrzymaj();
    }

    void ustawPredkosc(int wartosc) {
        predkosc = constrain(wartosc, -100, 100);

        int pwm = map(abs(predkosc), 0, 100, 0, PWM_MAX);

        bool kierunek = predkosc < 0;

        if (odwrocony) {
            kierunek = !kierunek;
        }

        digitalWrite(pinDIR, kierunek ? HIGH : LOW);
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

class CzujnikLinii {
private:
    int pin;
    int granica;
    bool wykrytoLinie;

public:
    CzujnikLinii(int pinCzujnika, int prog)
        : pin(pinCzujnika), granica(prog),
          wykrytoLinie(false) {}

    int odczytaj() {
        long suma = 0;

        for (int i = 0; i < LICZBA_POMIAROW; i++) {
            suma += analogRead(pin);
        }

        return suma / LICZBA_POMIAROW;
    }

    bool wykrywaLinie(int wartosc) {
        if (wartosc > granica + HISTEREZA) {
            wykrytoLinie = true;
        }
        else if (wartosc < granica - HISTEREZA) {
            wykrytoLinie = false;
        }

        return wykrytoLinie;
    }

    int pobierzGranice() const {
        return granica;
    }
};

class Robot {
private:
    Silnik lewySilnik;
    Silnik prawySilnik;

    CzujnikLinii lewyCzujnik;
    CzujnikLinii prawyCzujnik;

    int ostatniKierunek;
    bool obaCzarne;
    unsigned long poczatekKorekty;

public:
    Robot()
        : lewySilnik(L_PWM, L_DIR, false),
          prawySilnik(R_PWM, R_DIR, true),
          lewyCzujnik(L_CZUJNIK, GRANICA_L),
          prawyCzujnik(R_CZUJNIK, GRANICA_R),
          ostatniKierunek(0),
          obaCzarne(false),
          poczatekKorekty(0) {}

    void inicjalizuj() {
        lewySilnik.inicjalizuj();
        prawySilnik.inicjalizuj();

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
        int wartoscL = lewyCzujnik.odczytaj();
        int wartoscR = prawyCzujnik.odczytaj();

        bool lewy = lewyCzujnik.wykrywaLinie(wartoscL);
        bool prawy = prawyCzujnik.wykrywaLinie(wartoscR);

        digitalWrite(BUZZER, LOW);
        digitalWrite(LED, lewy || prawy);

        if (lewy && prawy) {
            if (!obaCzarne) {
                obaCzarne = true;
                poczatekKorekty = millis();
            }

            if (millis() - poczatekKorekty >= CZAS_KOREKTY) {
                zatrzymaj();
                return;
            }

            if (ostatniKierunek == -1) {
                lewySilnik.ustawPredkosc(MIN_PREDKOSC);
                prawySilnik.ustawPredkosc(PREDKOSC);
            }
            else if (ostatniKierunek == 1) {
                lewySilnik.ustawPredkosc(PREDKOSC);
                prawySilnik.ustawPredkosc(MIN_PREDKOSC);
            }
            else {
                zatrzymaj();
            }

            return;
        }

        obaCzarne = false;

        if (!lewy && !prawy) {
            lewySilnik.ustawPredkosc(PREDKOSC);
            prawySilnik.ustawPredkosc(PREDKOSC);
            return;
        }

        int bladL = wartoscL - GRANICA_L;
        int bladR = wartoscR - GRANICA_R;

        int blad = bladL - bladR;

        int korekta = abs((int)(KP * blad));

        korekta = constrain(
            korekta, 0, PREDKOSC - MIN_PREDKOSC
        );

        if (lewy) {
            ostatniKierunek = -1;

            lewySilnik.ustawPredkosc(PREDKOSC - korekta);
            prawySilnik.ustawPredkosc(PREDKOSC);
        }
        else if (prawy) {
            ostatniKierunek = 1;

            lewySilnik.ustawPredkosc(PREDKOSC);
            prawySilnik.ustawPredkosc(PREDKOSC - korekta);
        }
    }

    void diagnostyka() {
        zatrzymaj();

        int wartoscL = lewyCzujnik.odczytaj();
        int wartoscR = prawyCzujnik.odczytaj();

        bool lewy = lewyCzujnik.wykrywaLinie(wartoscL);
        bool prawy = prawyCzujnik.wykrywaLinie(wartoscR);

        Serial.print("Lewy: ");
        Serial.print(wartoscL);

        Serial.print(" | Prawy: ");
        Serial.print(wartoscR);

        Serial.print(" | Linia L: ");
        Serial.print(lewy);

        Serial.print(" | Linia R: ");
        Serial.println(prawy);
    }
};

Robot robot;

void setup() {
    Serial.begin(9600);
    robot.inicjalizuj();

    Serial.println("LineFollower v0.1.0");
}

void loop() {
    if (TRYB_TESTOWY) {
        robot.diagnostyka();
        delay(250);
    }
    else {
        robot.aktualizuj();
    }
}
