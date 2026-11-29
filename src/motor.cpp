#include "motor.h"

#include <chrono>

using namespace std::chrono_literals;

MotorSimulacion::MotorSimulacion(std::function<void()> alActualizar)
    : central_(CentralComando105::instancia()), alActualizar_(std::move(alActualizar)) {}

MotorSimulacion::~MotorSimulacion() {
    detener();
}

void MotorSimulacion::reiniciar(Escenario escenario) {
    detener();
    central_.reiniciar(escenario);
    iniciar();
}

void MotorSimulacion::iniciar() {
    pausa_ = true;
    activo_ = true;
    reloj_ = std::thread([this] {
        while (esperar(65ms)) {
            {
                const std::lock_guard<std::mutex> bloqueo(control_);
                if (activo_ && !pausa_) central_.avanzarReloj(0.3);
            }
            alActualizar_();
        }
    });
    incendios_ = std::thread([this] {
        double ultimo = 0;
        while (esperar(160ms)) central_.propagarIncendios(ultimo);
    });
    resolucion_ = std::thread([this] {
        double ultimo = 0;
        while (esperar(80ms)) central_.resolverIncidentes(ultimo);
    });
}

bool MotorSimulacion::esperar(std::chrono::milliseconds periodo) {
    std::unique_lock<std::mutex> bloqueo(control_);
    return !despertar_.wait_for(bloqueo, periodo, [this] { return !activo_; });
}

void MotorSimulacion::detener() {
    {
        const std::lock_guard<std::mutex> bloqueo(control_);
        activo_ = false;
    }
    despertar_.notify_all();
    if (reloj_.joinable()) reloj_.join();
    if (incendios_.joinable()) incendios_.join();
    if (resolucion_.joinable()) resolucion_.join();
    for (auto& [id, hilo] : unidades_) {
        if (hilo.joinable()) hilo.join();
    }
    unidades_.clear();
}

bool MotorSimulacion::pausado() const { return pausa_; }
void MotorSimulacion::pausar(bool pausa) {
    const std::lock_guard<std::mutex> bloqueo(control_);
    pausa_ = pausa;
}

ResultadoDespacho MotorSimulacion::despachar(const SolicitudDespacho& solicitud) {
    return central_.despachar(solicitud, [this](int id) {
        if (!unidades_.contains(id)) {
            unidades_.try_emplace(id, &MotorSimulacion::cicloUnidad, this, id);
        }
    });
}

void MotorSimulacion::cicloUnidad(int id) {
    while (esperar(50ms)) central_.moverUnidad(id);
}
