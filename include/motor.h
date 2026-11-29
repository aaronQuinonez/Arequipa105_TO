#pragma once

#include "central.h"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <thread>

class MotorSimulacion {
public:
    explicit MotorSimulacion(std::function<void()> alActualizar);
    ~MotorSimulacion();
    MotorSimulacion(const MotorSimulacion&) = delete;
    MotorSimulacion& operator=(const MotorSimulacion&) = delete;

    void reiniciar(Escenario escenario);
    void detener();
    bool pausado() const;
    void pausar(bool pausa);
    ResultadoDespacho despachar(const SolicitudDespacho& solicitud);

private:
    bool esperar(std::chrono::milliseconds periodo);
    void iniciar();
    void cicloUnidad(int id);

    CentralComando105& central_;
    std::function<void()> alActualizar_;
    std::atomic<bool> activo_{false};
    std::atomic<bool> pausa_{true};
    std::mutex control_;
    std::condition_variable despertar_;
    std::thread reloj_;
    std::thread incendios_;
    std::thread resolucion_;
    std::map<int, std::thread> unidades_;
};
