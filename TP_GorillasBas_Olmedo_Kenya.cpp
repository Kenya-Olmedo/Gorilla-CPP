#include <iostream>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>
#include <iomanip>
#include <limits>
#include <thread>
#include <chrono>

// Necesario para habilitar colores en la consola de Windows
#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

// ── Constantes de física ─────────────────────────────────────────────────────
const double GRAVEDAD      = 9.8;
const double VIENTO_ESCALA = 0.3;
const double PI            = 3.14159265358979;

// ── Dimensiones del mapa ─────────────────────────────────────────────────────
const int ANCHO_MAPA    = 79;
const int ALTO_MAPA     = 22;
const int ROUNDS_GANAR  = 3;

// ── Posición del sol ─────────────────────────────────────────────────────────
const int SOL_COL       = ANCHO_MAPA / 2;
const int SOL_FILA      = 1;
const int SOL_RADIO     = 3;

// ── Códigos de color ANSI ────────────────────────────────────────────────────
const string RESET      = "\033[0m";
const string BOLD       = "\033[1m";
const string AMARILLO   = "\033[33m";
const string AMARILLO_B = "\033[93m";
const string VERDE      = "\033[32m";
const string VERDE_B    = "\033[92m";
const string ROJO       = "\033[31m";
const string ROJO_B     = "\033[91m";
const string CYAN       = "\033[36m";
const string CYAN_B     = "\033[96m";
const string BLANCO_B   = "\033[97m";
const string GRIS       = "\033[90m";

const string COLORES_EDIFICIO[] = {"\033[34m", "\033[35m", "\033[36m", "\033[33m", "\033[31m"};
const int NUM_COLORES = 5;

// ── Estructuras ──────────────────────────────────────────────────────────────
struct Edificio {
    int columna, ancho, altura, colorIdx;
    vector<vector<bool>> dano;
};

struct Jugador {
    string nombre;
    int columna, fila, victorias;
    bool vivo;
};

struct EstadoJuego {
    vector<Edificio> edificios;
    Jugador jugador[2];
    int turno, ronda;
    double viento;
    bool solImpactado;
};

// ── Prototipos ───────────────────────────────────────────────────────────────
void limpiarPantalla();
void pausa(int ms);
void limpiarBuffer();
double pedirDouble(const string& mensaje, double minVal, double maxVal);
void mostrarBienvenida();
void inicializarRonda(EstadoJuego& estado);
void generarEscenario(EstadoJuego& estado);
void ubicarGorilas(EstadoJuego& estado);
void dibujarMapa(const EstadoJuego& estado, int proyX = -1, int proyY = -1);
void aplicarExplosion(EstadoJuego& estado, double x, double y);
bool detectarImpacto(double x, double y, EstadoJuego& estado, int tirador, bool aplicarDano);
void animarProyectil(EstadoJuego& estado, double x0, double y0, double vx, double vy, int tirador);
bool realizarDisparo(EstadoJuego& estado);
void mostrarMarcador(const EstadoJuego& estado);
bool preguntarReinicio();

// ── Funciones de Utilidad ────────────────────────────────────────────────────
void limpiarPantalla() {
    // \033[H mueve el cursor al inicio sin borrar, evitando el parpadeo
    cout << "\033[H";
}

void borrarPantallaCompleta() {
    // Se usa solo al cambiar de ronda o empezar el juego
    cout << "\033[H\033[J";
}

void pausa(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}
void limpiarBuffer() {
    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
}

double pedirDouble(const string& mensaje, double minVal, double maxVal) {
    double valor;
    while (true) {
        cout << mensaje;
        if (cin >> valor && valor >= minVal && valor <= maxVal) break;
        cout << ROJO << "  Valor invalido (" << minVal << "-" << maxVal << ")." << RESET << endl;
        limpiarBuffer();
    }
    return valor;
}

// ── Lógica de Dibujo ─────────────────────────────────────────────────────────
void dibujarMapa(const EstadoJuego& estado, int proyX, int proyY) {
    vector<string> mapa(ALTO_MAPA, string(ANCHO_MAPA, ' '));
    vector<vector<string>> colorMapa(ALTO_MAPA, vector<string>(ANCHO_MAPA, ""));

    // Dibujar Sol
    string cara = estado.solImpactado ? ":o" : ":)";
    for(int i=-1; i<=0; i++) {
        mapa[SOL_FILA][SOL_COL+i] = cara[i+1];
        colorMapa[SOL_FILA][SOL_COL+i] = AMARILLO_B + BOLD;
    }

    // Dibujar Edificios
    for (const auto& ed : estado.edificios) {
        string colEd = COLORES_EDIFICIO[ed.colorIdx % NUM_COLORES] + BOLD;
        int techo = ALTO_MAPA - 1 - ed.altura;
        for (int f = techo; f < ALTO_MAPA - 1; f++) {
            for (int c = ed.columna; c < ed.columna + ed.ancho && c < ANCHO_MAPA; c++) {
                if (!ed.dano[f - techo][c - ed.columna]) {
                    mapa[f][c] = (f == techo) ? '_' : '#';
                    colorMapa[f][c] = colEd;
                }
            }
        }
    }

    // Dibujar Gorilas
    for (int j = 0; j < 2; j++) {
        if (!estado.jugador[j].vivo) continue;
        int f = estado.jugador[j].fila, c = estado.jugador[j].columna;
        string colG = VERDE_B + BOLD;
        mapa[f-1][c-1]='\\'; mapa[f-1][c]='O'; mapa[f-1][c+1]='/';
        mapa[f][c-1]='/';   mapa[f][c]=(j==0?'1':'2'); mapa[f][c+1]='\\';
        for(int df=-1; df<=0; df++) for(int dc=-1; dc<=1; dc++) colorMapa[f+df][c+dc] = colG;
    }

    // Proyectil
    if (proyX >= 0 && proyX < ANCHO_MAPA && proyY >= 0 && proyY < ALTO_MAPA) {
        mapa[proyY][proyX] = 'o';
        colorMapa[proyY][proyX] = ROJO_B + BOLD;
    }

    // Renderizado a pantalla
    string output = BLANCO_B + "  +" + string(ANCHO_MAPA, '-') + "+\n" + RESET;
    for (int f = 0; f < ALTO_MAPA; f++) {
        output += BLANCO_B + "  |" + RESET;
        for (int c = 0; c < ANCHO_MAPA; c++) {
            if (!colorMapa[f][c].empty()) output += colorMapa[f][c] + mapa[f][c] + RESET;
            else output += mapa[f][c];
        }
        output += BLANCO_B + "|\n" + RESET;
    }
    output += BLANCO_B + "  +" + string(ANCHO_MAPA, '-') + "+\n" + RESET;
    cout << output;
}

// ── Lógica de Juego ──────────────────────────────────────────────────────────
void generarEscenario(EstadoJuego& estado) {
    estado.edificios.clear();
    int col = 1;
    while (col < ANCHO_MAPA - 10) {
        Edificio e;
        e.columna = col;
        e.ancho = 5 + rand() % 6;
        e.altura = 5 + rand() % 12;
        e.colorIdx = rand() % NUM_COLORES;
        e.dano.assign(e.altura, vector<bool>(e.ancho, false));
        estado.edificios.push_back(e);
        col += e.ancho + 1;
    }
}

void ubicarGorilas(EstadoJuego& estado) {
    const Edificio& e0 = estado.edificios[1];
    const Edificio& e1 = estado.edificios[estado.edificios.size() - 2];
    estado.jugador[0].columna = e0.columna + e0.ancho / 2;
    estado.jugador[0].fila = ALTO_MAPA - 1 - e0.altura - 1;
    estado.jugador[1].columna = e1.columna + e1.ancho / 2;
    estado.jugador[1].fila = ALTO_MAPA - 1 - e1.altura - 1;
}

void aplicarExplosion(EstadoJuego& estado, double x, double y) {
    int px = (int)x, py = (int)y;
    for (auto& ed : estado.edificios) {
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                int c = px + dx, f = py + dy;
                int techo = ALTO_MAPA - 1 - ed.altura;
                if (c >= ed.columna && c < ed.columna + ed.ancho && f >= techo && f < ALTO_MAPA - 1)
                    ed.dano[f - techo][c - ed.columna] = true;
            }
        }
    }
}

bool detectarImpacto(double x, double y, EstadoJuego& estado, int tirador, bool aplicarDano) {
    int col = (int)x, fil = (int)y;
    if (col < 0 || col >= ANCHO_MAPA || fil >= ALTO_MAPA - 1) return true;

    for (auto& ed : estado.edificios) {
        if (col >= ed.columna && col < ed.columna + ed.ancho) {
            int techo = ALTO_MAPA - 1 - ed.altura;
            if (fil >= techo && fil < ALTO_MAPA - 1 && !ed.dano[fil - techo][col - ed.columna]) {
                if (aplicarDano) aplicarExplosion(estado, x, y);
                return true;
            }
        }
    }

    int obj = 1 - tirador;
    if (abs(x - estado.jugador[obj].columna) <= 1 && abs(y - estado.jugador[obj].fila) <= 1) {
        if (aplicarDano) estado.jugador[obj].vivo = false;
        return true;
    }
    return false;
}

void animarProyectil(EstadoJuego& estado, double x0, double y0, double vx, double vy, int tirador) {
    double dt = 0.12, px = x0, py = y0, pvx = vx, pvy = vy;
    while (true) {
        pvy += GRAVEDAD * dt;
        px += (pvx + estado.viento * VIENTO_ESCALA) * dt;
        py += pvy * dt;

        if (px < 0 || px >= ANCHO_MAPA || py >= ALTO_MAPA - 1) break;
        if (sqrt(pow(px-SOL_COL,2)+pow(py-SOL_FILA,2)) < SOL_RADIO) estado.solImpactado = true;

        if (detectarImpacto(px, py, estado, tirador, false)) {
            detectarImpacto(px, py, estado, tirador, true);
            break;
        }
        limpiarPantalla();
        cout << CYAN << " Lanzando..." << RESET << endl;
        dibujarMapa(estado, (int)px, (int)py);
        pausa(30);
    }
    limpiarPantalla();
    dibujarMapa(estado);
}

bool realizarDisparo(EstadoJuego& estado) {
    int t = estado.turno;
    borrarPantallaCompleta();
    cout << VERDE_B << " TURNO DE: " << estado.jugador[t].nombre << RESET 
         << " | Viento: " << estado.viento << (estado.viento > 0 ? " ->" : " <-") << endl;
    dibujarMapa(estado);
    double ang = pedirDouble(" Angulo (0-90): ", 0, 90);
    double vel = pedirDouble(" Velocidad (1-150): ", 1, 150);
    double rad = ang * PI / 180.0;
    animarProyectil(estado, estado.jugador[t].columna, estado.jugador[t].fila, (t == 0 ? 1 : -1) * vel * cos(rad), -vel * sin(rad), t);
    return !estado.jugador[1 - t].vivo;
}

// ── Main ─────────────────────────────────────────────────────────────────────
int main() {
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD dwMode = 0;
    GetConsoleMode(hOut, &dwMode);
    SetConsoleMode(hOut, dwMode | 0x0004);
#endif
    srand(time(0));
    EstadoJuego estado;
    estado.ronda = 0;           // ← inicializar
    estado.solImpactado = false; // ← inicializar
    borrarPantallaCompleta();
    cout << AMARILLO_B << "--- GORILLAS++ ---" << RESET << endl;
    cout << "Nombre J1: "; cin >> estado.jugador[0].nombre;
    cout << "Nombre J2: "; cin >> estado.jugador[1].nombre;
    estado.jugador[0].victorias = estado.jugador[1].victorias = 0;

    bool jugar = true;
    while (jugar) {
        estado.ronda++;
        estado.solImpactado = false; // ← resetear cada ronda
        estado.jugador[0].vivo = estado.jugador[1].vivo = true;
        estado.viento = (rand() % 40 - 20) / 5.0;
        estado.turno = rand() % 2;
        generarEscenario(estado);
        ubicarGorilas(estado);

        while (estado.jugador[0].vivo && estado.jugador[1].vivo) {
            if (realizarDisparo(estado)) break;
            estado.turno = 1 - estado.turno;
            pausa(1000);
        }

        // ← determinar ganador correctamente
        int ganador = (!estado.jugador[1].vivo) ? 0 : 1;
        estado.jugador[ganador].victorias++;

        borrarPantallaCompleta();
        dibujarMapa(estado);
        cout << ROJO_B << "\n ¡" << estado.jugador[ganador].nombre 
             << " GANA LA RONDA! " 
             << "(" << estado.jugador[ganador].victorias << "/" << ROUNDS_GANAR << ")"
             << RESET << endl;
        pausa(2000);

        if (estado.jugador[ganador].victorias >= ROUNDS_GANAR) {
            cout << AMARILLO_B << "\n ¡" << estado.jugador[ganador].nombre 
                 << " ES EL CAMPEON!" << RESET << endl;
            jugar = false;
        }
    }
    cout << GRIS << "\n Presiona Enter para salir..." << RESET;
    limpiarBuffer(); cin.get();
    return 0;
}