#pragma once

#include "dominio.h"

#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <random>

struct VistaIncidente {
    int id;
    ContextoIncidente datos;
    TipoIncidente tipo;
    EstadoIncidente estado;
    double prioridad;
    double progreso;
    double hectareas;
    double direccion;
    std::optional<double> euclidiana;
    std::optional<double> manhattan;
};

struct VistaBrigada {
    std::string nombre;
    int incidente;
    Recursos recursos;
    std::vector<int> unidades;
};

struct VistaCentral {
    Escenario escenario;
    Condiciones condiciones;
    double segundos;
    double combustibleLibre;
    double combustibleReservado;
    double combustibleConsumido;
    int resueltos;
    int sismos;
    std::vector<Unidad> unidades;
    std::vector<VistaIncidente> incidentes;
    std::vector<VistaBrigada> brigadas;
    std::map<int, Metrica> rutas;
    std::vector<std::string> telemetria;
    std::size_t totalRegistros;
};

struct SolicitudDespacho {
    int incidente;
    Perfil perfil;
    Metrica metrica;
    std::vector<TipoUnidad> componentes;
};

struct ResultadoDespacho {
    std::string mensaje;
    std::vector<int> unidades;
};

class CentralComando105 {
public:
    static CentralComando105& instancia();
    CentralComando105(const CentralComando105&) = delete;
    CentralComando105& operator=(const CentralComando105&) = delete;

    void reiniciar(Escenario escenario);
    void cambiarEscenario(Escenario escenario);
    void ajustarViento(double kmh);
    int clonar(TipoUnidad tipo, int distrito);
    int detonarSismo();
    ResultadoDespacho despachar(const SolicitudDespacho& solicitud,
                                const std::function<void(int)>& prepararUnidad);

    void avanzarReloj(double segundos);
    void propagarIncendios(double& ultimo);
    void moverUnidad(int id);
    void resolverIncidentes(double& ultimo);

    VistaCentral instantanea() const;
    std::string reporte() const;

private:
    CentralComando105() = default;

    struct Mision {
        int incidente;
        Metrica ruta;
        double reserva;
        double instanteMovimiento;
    };

    struct Replica {
        double instante;
        int origen;
    };

    void aplicarEscenario(Escenario escenario);
    void registrar(std::string mensaje);
    int alta(const IncidenteFactory& creador, ContextoIncidente contexto);
    int generarSismo(double magnitud, int distrito, int origen = 0);
    void generarIncidente();
    double velocidad(const Unidad& unidad, int distrito) const;

    mutable std::mutex mtxCentral;
    CatalogoUnidades catalogo_;
    std::vector<std::shared_ptr<Unidad>> flota_;
    std::vector<std::unique_ptr<IncidenteUrbano>> incidentes_;
    std::map<int, BrigadaRespuesta> brigadas_;
    std::map<int, Mision> misiones_;
    std::vector<Registro> historial_;
    std::vector<Replica> replicas_;
    std::mt19937 azar_{105};
    Escenario escenario_ = Escenario::EscenarioTemporadaSeca;
    Condiciones condiciones_{};
    double segundos_ = 0;
    double siguiente_ = 0;
    double libre_ = 0;
    double reservado_ = 0;
    double consumido_ = 0;
    int resueltos_ = 0;
    int sismos_ = 0;
};

Perfil perfilRecomendado(const VistaIncidente& incidente);
