#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <algorithm>

using namespace std;

/**
 * Estructura que representa un proceso en el sistema
 * Almacena toda la información necesaria para la planificación y métricas
 */
struct Proceso {
    string etiqueta;        // Identificador del proceso (p1, p2, etc.)
    int burstTime;          // Tiempo total de CPU requerido
    int arrivalTime;        // Momento en que llega el proceso
    int cola;               // Cola asignada (1, 2 o 3)
    int prioridad;          // Prioridad dentro de su cola (5=alta, 1=baja)
    int tiempoRestante;     // Tiempo de CPU que le falta ejecutar
    int tiempoInicio;       // Momento de la primera ejecución
    int tiempoFinalizacion; // Momento cuando termina completamente
    int tiempoEspera;       // Tiempo total esperando en cola (WT)
    int tiempoRespuesta;    // Tiempo hasta primera ejecución (RT)
    bool iniciado;          // Bandera para saber si ya comenzó
    
    // Constructor que inicializa el proceso
    Proceso(string e, int bt, int at, int q, int p) : 
        etiqueta(e), burstTime(bt), arrivalTime(at), cola(q), prioridad(p),
        tiempoRestante(bt), tiempoInicio(-1), tiempoFinalizacion(0), 
        tiempoEspera(0), tiempoRespuesta(0), iniciado(false) {}
};

/**
 * Clase que implementa el simulador del algoritmo MLQ
 * Maneja múltiples colas con diferentes políticas de scheduling
 */
class SimuladorMLQ {
private:
    vector<Proceso> procesos;           // Lista de todos los procesos
    vector<vector<int>> colas;          // Colas de planificación (almacenan índices)
    int numColas;                       // Número de colas (3 en este caso)
    vector<int> quantum;                // Quantum para cada cola
    int tiempoActual;                   // Reloj del sistema
    string nombreArchivo;               // Nombre del archivo de entrada
    vector<string> ordenEjecucion;      // Orden en que se ejecutan los procesos
    
public:
    /**
     * Constructor: Inicializa las colas y configura los quantum
     * Cola 1: RR con quantum 1
     * Cola 2: RR con quantum 3
     * Cola 3: SJF (sin quantum, -2 indica SJF)
     */
    SimuladorMLQ() : numColas(3), tiempoActual(0) {
        colas.resize(numColas);
        quantum.resize(numColas);
        quantum[0] = 1;   // Cola 1: Round Robin con quantum 1
        quantum[1] = 3;   // Cola 2: Round Robin con quantum 3
        quantum[2] = -2;  // Cola 3: SJF (-2 es una bandera especial)
    }
    
    /**
     * Lee el archivo de entrada con los procesos
     * Formato esperado: etiqueta; BT; AT; Q; Pr
     * Intenta múltiples rutas para encontrar el archivo
     */
    bool leerArchivo(const string& archivo) {
        nombreArchivo = archivo;
        
        // Lista de posibles ubicaciones del archivo
        vector<string> rutasAIntentar = {
            archivo,                    // Directorio actual
            "../" + archivo,            // Directorio padre (Unix/Linux)
            "..\\" + archivo,           // Directorio padre (Windows)
            "output/" + archivo,        // Subdirectorio output
            "output\\" + archivo        // Subdirectorio output (Windows)
        };
        
        ifstream file;
        bool archivoEncontrado = false;
        string rutaUsada = "";
        
        // Intentar abrir el archivo en cada ubicación
        for (const auto& ruta : rutasAIntentar) {
            file.open(ruta);
            if (file.is_open()) {
                archivoEncontrado = true;
                rutaUsada = ruta;
                break;
            }
        }
        
        // Si no se encuentra el archivo, mostrar error
        if (!archivoEncontrado) {
            cout << "Error: No se pudo abrir el archivo " << archivo << endl;
            cout << "Asegurate de que el archivo existe en alguna de estas ubicaciones:" << endl;
            cout << "  - Carpeta actual" << endl;
            cout << "  - Carpeta padre (../)" << endl;
            cout << "  - Carpeta output/" << endl;
            return false;
        }
        
        cout << "Archivo encontrado en: " << rutaUsada << endl;
        
        string linea;
        // Leer línea por línea
        while (getline(file, linea)) {
            // Ignorar comentarios (líneas que empiezan con #) y líneas vacías
            if (linea.empty() || linea[0] == '#') continue;
            
            // Reemplazar punto y coma por espacios para facilitar parsing
            replace(linea.begin(), linea.end(), ';', ' ');
            
            stringstream ss(linea);
            string etiqueta;
            int bt, at, q, pr;
            
            // Leer los datos del proceso
            if (ss >> etiqueta >> bt >> at >> q >> pr) {
                procesos.push_back(Proceso(etiqueta, bt, at, q, pr));
            }
        }
        
        file.close();
        
        if (procesos.empty()) {
            cout << "Advertencia: No se leyeron procesos del archivo." << endl;
            return false;
        }
        
        cout << "Se leyeron " << procesos.size() << " procesos exitosamente." << endl;
        return true;
    }
    
    /**
     * Función principal que ejecuta la simulación del algoritmo MLQ
     * Implementa la lógica de planificación con prioridad estricta entre colas
     */
    void ejecutar() {
        cout << "\nConfiguracion MLQ:" << endl;
        cout << "  Cola 1: Round Robin (quantum = 1)" << endl;
        cout << "  Cola 2: Round Robin (quantum = 3)" << endl;
        cout << "  Cola 3: SJF (Shortest Job First)" << endl;
        cout << endl;
        
        // Ordenar procesos por tiempo de llegada para procesarlos en orden
        sort(procesos.begin(), procesos.end(), 
             [](const Proceso& a, const Proceso& b) { 
                 // Si llegan al mismo tiempo, ordenar por cola y prioridad
                 if (a.arrivalTime == b.arrivalTime) {
                     if (a.cola == b.cola) {
                         return a.prioridad > b.prioridad;
                     }
                     return a.cola < b.cola;
                 }
                 return a.arrivalTime < b.arrivalTime; 
             });
        
        size_t indiceProceso = 0;     // Índice del siguiente proceso a llegar
        int procesosCompletados = 0;   // Contador de procesos finalizados
        
        // CICLO PRINCIPAL: continúa hasta que todos los procesos terminen
        while (procesosCompletados < procesos.size()) {
            
            // PASO 1: AGREGAR PROCESOS QUE HAN LLEGADO
            // Revisar si hay procesos nuevos que llegaron en este momento
            while (indiceProceso < procesos.size() && 
                   procesos[indiceProceso].arrivalTime <= tiempoActual) {
                
                // Obtener el índice de la cola (ajustar porque las colas son 1,2,3 pero los índices 0,1,2)
                int colaIdx = procesos[indiceProceso].cola - 1;
                
                if (colaIdx >= 0 && colaIdx < numColas) {
                    // Agregar el índice del proceso a su cola correspondiente
                    colas[colaIdx].push_back(indiceProceso);
                    
                    // IMPORTANTE: Si es la cola SJF, ordenar por tiempo restante
                    // Esto mantiene los procesos más cortos al principio
                    if (quantum[colaIdx] == -2) {
                        sort(colas[colaIdx].begin(), colas[colaIdx].end(),
                             [this](int a, int b) {
                                 // Si tienen el mismo tiempo, usar prioridad como desempate
                                 if (procesos[a].tiempoRestante == procesos[b].tiempoRestante) {
                                     return procesos[a].prioridad > procesos[b].prioridad;
                                 }
                                 return procesos[a].tiempoRestante < procesos[b].tiempoRestante;
                             });
                    }
                }
                indiceProceso++;
            }
            
            // PASO 2: SELECCIONAR PROCESO A EJECUTAR
            // Buscar la cola de mayor prioridad que tenga procesos
            // PRIORIDAD ESTRICTA: Cola 1 > Cola 2 > Cola 3
            int colaActual = -1;
            for (int i = 0; i < numColas; i++) {
                if (!colas[i].empty()) {
                    colaActual = i;
                    break;  // Tomar la primera cola no vacía (mayor prioridad)
                }
            }
            
            // Si no hay procesos listos, avanzar el reloj
            if (colaActual == -1) {
                tiempoActual++;
                continue;
            }
            
            // PASO 3: EXTRAER PROCESO DE LA COLA
            // Tomar el primer proceso de la cola seleccionada
            int idx = colas[colaActual][0];
            colas[colaActual].erase(colas[colaActual].begin());
            
            // Registrar el tiempo de inicio si es la primera vez que se ejecuta
            if (!procesos[idx].iniciado) {
                procesos[idx].tiempoInicio = tiempoActual;
                // RT = tiempo de primera ejecución - tiempo de llegada
                procesos[idx].tiempoRespuesta = tiempoActual - procesos[idx].arrivalTime;
                procesos[idx].iniciado = true;
            }
            
            // PASO 4: DETERMINAR CUÁNTO TIEMPO EJECUTAR
            int tiempoEjecucion;
            if (quantum[colaActual] == -2) {
                // SJF: ejecutar hasta completar (no es preemptivo)
                tiempoEjecucion = procesos[idx].tiempoRestante;
            } else {
                // Round Robin: ejecutar máximo el quantum o hasta que termine
                tiempoEjecucion = min(quantum[colaActual], procesos[idx].tiempoRestante);
            }
            
            // PASO 5: EJECUTAR EL PROCESO
            ordenEjecucion.push_back(procesos[idx].etiqueta);
            tiempoActual += tiempoEjecucion;           // Avanzar el reloj
            procesos[idx].tiempoRestante -= tiempoEjecucion;  // Reducir tiempo restante
            
            // PASO 6: AGREGAR PROCESOS QUE LLEGARON DURANTE LA EJECUCIÓN
            // Esto es importante porque pueden llegar procesos de mayor prioridad
            while (indiceProceso < procesos.size() && 
                   procesos[indiceProceso].arrivalTime <= tiempoActual) {
                
                int colaIdx = procesos[indiceProceso].cola - 1;
                if (colaIdx >= 0 && colaIdx < numColas) {
                    colas[colaIdx].push_back(indiceProceso);
                    
                    // Si es SJF, reordenar
                    if (quantum[colaIdx] == -2) {
                        sort(colas[colaIdx].begin(), colas[colaIdx].end(),
                             [this](int a, int b) {
                                 if (procesos[a].tiempoRestante == procesos[b].tiempoRestante) {
                                     return procesos[a].prioridad > procesos[b].prioridad;
                                 }
                                 return procesos[a].tiempoRestante < procesos[b].tiempoRestante;
                             });
                    }
                }
                indiceProceso++;
            }
            
            // PASO 7: VERIFICAR SI EL PROCESO TERMINÓ
            if (procesos[idx].tiempoRestante == 0) {
                // Proceso completado: registrar tiempo de finalización
                procesos[idx].tiempoFinalizacion = tiempoActual;
                procesosCompletados++;
            } else {
                // Proceso NO completado: regresa al final de su cola
                colas[colaActual].push_back(idx);
                
                // Si es SJF, reordenar porque el tiempo restante cambió
                if (quantum[colaActual] == -2) {
                    sort(colas[colaActual].begin(), colas[colaActual].end(),
                         [this](int a, int b) {
                             if (procesos[a].tiempoRestante == procesos[b].tiempoRestante) {
                                 return procesos[a].prioridad > procesos[b].prioridad;
                             }
                             return procesos[a].tiempoRestante < procesos[b].tiempoRestante;
                         });
                }
            }
        }
        
        // CALCULAR MÉTRICAS FINALES
        for (auto& p : procesos) {
            // TAT = CT - AT
            int turnaroundTime = p.tiempoFinalizacion - p.arrivalTime;
            // WT = TAT - BT
            p.tiempoEspera = turnaroundTime - p.burstTime;
        }
    }
    
    /**
     * Genera el archivo de salida con los resultados
     * Calcula promedios de todas las métricas
     */
    void generarSalida(const string& archivoSalida) {
        ofstream out(archivoSalida);
        if (!out.is_open()) {
            cout << "Error: No se pudo crear el archivo de salida" << endl;
            return;
        }
        
        // Escribir encabezado
        out << "# archivo: " << nombreArchivo << endl;
        out << "# etiqueta; BT; AT; Q; Pr; WT; CT; RT; TAT" << endl;
        
        // Ordenar procesos alfabéticamente por etiqueta para la salida
        sort(procesos.begin(), procesos.end(), 
             [](const Proceso& a, const Proceso& b) { 
                 return a.etiqueta < b.etiqueta; 
             });
        
        // Variables para calcular promedios
        double sumWT = 0, sumCT = 0, sumRT = 0, sumTAT = 0;
        
        // Escribir datos de cada proceso
        for (const auto& p : procesos) {
            int TAT = p.tiempoFinalizacion - p.arrivalTime;
            
            out << p.etiqueta << "; "
                << p.burstTime << "; "
                << p.arrivalTime << "; "
                << p.cola << "; "
                << p.prioridad << "; "
                << p.tiempoEspera << "; "
                << p.tiempoFinalizacion << "; "
                << p.tiempoRespuesta << "; "
                << TAT << endl;
            
            sumWT += p.tiempoEspera;
            sumCT += p.tiempoFinalizacion;
            sumRT += p.tiempoRespuesta;
            sumTAT += TAT;
        }
        
        // Escribir promedios
        int n = procesos.size();
        out << endl;
        out << fixed << setprecision(1);
        out << "WT=" << sumWT/n << "; "
            << "CT=" << sumCT/n << "; "
            << "RT=" << sumRT/n << "; "
            << "TAT=" << sumTAT/n << ";" << endl;
        
        out.close();
        
        // Mostrar resultados en consola
        cout << "\n=== RESULTADOS ===" << endl;
        cout << "# archivo: " << nombreArchivo << endl;
        cout << "# etiqueta; BT; AT; Q; Pr; WT; CT; RT; TAT" << endl;
        
        for (const auto& p : procesos) {
            int TAT = p.tiempoFinalizacion - p.arrivalTime;
            
            cout << p.etiqueta << "; "
                 << p.burstTime << "; "
                 << p.arrivalTime << "; "
                 << p.cola << "; "
                 << p.prioridad << "; "
                 << p.tiempoEspera << "; "
                 << p.tiempoFinalizacion << "; "
                 << p.tiempoRespuesta << "; "
                 << TAT << endl;
        }
        
        cout << endl;
        cout << fixed << setprecision(1);
        cout << "WT=" << sumWT/n << "; "
             << "CT=" << sumCT/n << "; "
             << "RT=" << sumRT/n << "; "
             << "TAT=" << sumTAT/n << ";" << endl;
        
        cout << "\nResultados guardados en: " << archivoSalida << endl;
    }
};

int main() {
    cout << "=== SIMULADOR DE ALGORITMO MLQ ===" << endl;
    cout << "Ingrese el nombre del archivo de entrada: ";
    string nombreArchivo;
    cin >> nombreArchivo;
    
    SimuladorMLQ simulador;
    
    if (simulador.leerArchivo(nombreArchivo)) {
        cout << "\nEjecutando simulacion MLQ..." << endl;
        simulador.ejecutar();
        
        // Generar nombre de archivo de salida
        string archivoSalida = nombreArchivo;
        size_t pos = archivoSalida.find(".txt");
        if (pos != string::npos) {
            archivoSalida.insert(pos, "_salida");
        } else {
            archivoSalida += "_salida.txt";
        }
        
        simulador.generarSalida(archivoSalida);
    }
    
    return 0;
}