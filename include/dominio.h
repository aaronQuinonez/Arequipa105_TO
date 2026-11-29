#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <queue>
#include <string>
#include <vector>

struct Punto {
    double x = 0;
    double y = 0;
};

enum class Metrica { Manhattan, Euclidiana };
double distancia(Punto a, Punto b, Metrica metrica);

struct Distrito {
    std::string nombre;
    Punto centro;
    int vulnerabilidad;
    double trafico;
    bool periurbano;
};

const std::vector<Distrito>& distritos();

enum class TipoIncidente { Urbano, Transito, Medico, Forestal, Sismo };
enum class EstadoIncidente { Pendiente, EnRuta, Atencion, Resuelto };
enum class TipoUnidad { Patrulla, Ambulancia, Bomberos, Rescate, Cisterna, Drone, Canina, Maquinaria, Serfor };
enum class EstadoUnidad { Disponible, EnRuta, EnSitio, Retorno };
std::string nombre(TipoUnidad tipo);
std::string nombre(EstadoIncidente estado);
std::string nombre(EstadoUnidad estado);

struct Recursos {
    int personal = 0;
    int agua = 0;
    int capacidad = 0;
    Recursos operator+(const Recursos& otro) const;
};

struct Unidad {
    TipoUnidad tipo;
    Recursos recursos;
    double velocidad;
    double consumo;
    int id = 0;
    int distritoBase = 0;
    Punto posicion;
    EstadoUnidad estado = EstadoUnidad::Disponible;

    std::unique_ptr<Unidad> clone() const;
};

class CatalogoUnidades {
public:
    CatalogoUnidades();
    std::shared_ptr<Unidad> clonar(TipoUnidad tipo, int id, int distrito) const;
private:
    std::vector<std::unique_ptr<Unidad>> prototipos_;
};

struct BrigadaRespuesta {
    std::string nombre;
    std::vector<std::shared_ptr<Unidad>> unidades;
    Recursos recursos;
};

class BrigadaBuilder {
public:
    explicit BrigadaBuilder(std::string nombre);
    BrigadaBuilder& agregar(std::shared_ptr<Unidad> unidad);
    BrigadaRespuesta construir() &&;
private:
    BrigadaRespuesta brigada_;
};

enum class Perfil { Personalizada, USAR, Forestal, Urbana, Medica };
class DirectorDespacho {
public:
    static std::vector<TipoUnidad> requisitos(Perfil perfil);
    static std::string nombrePerfil(Perfil perfil);
    BrigadaRespuesta construir(Perfil perfil, const std::vector<std::shared_ptr<Unidad>>& unidades) const;
};

struct ContextoIncidente {
    int distrito;
    Punto posicion;
    int severidad;
    double instante;
    std::string detalle;
    int origen = 0;
};

class IncidenteUrbano {
public:
    explicit IncidenteUrbano(const ContextoIncidente& datos);
    virtual ~IncidenteUrbano() = default;
    virtual TipoIncidente tipo() const;
    virtual void evolucionar(double segundos, double factorClima, double viento, double direccion);
    virtual double carga() const;
    int vulnerabilidad() const;
    double prioridad(double ahora) const;
    bool operator<(const IncidenteUrbano& otro) const;

    ContextoIncidente datos;
    int id = 0;
    EstadoIncidente estado = EstadoIncidente::Pendiente;
    double progreso = 0;
    double resueltoEn = 0;
    double edad = 0;
};

class AccidenteTransito final : public IncidenteUrbano {
public:
    using IncidenteUrbano::IncidenteUrbano;
    TipoIncidente tipo() const override;
    double carga() const override;
};

class EmergenciaMedica final : public IncidenteUrbano {
public:
    using IncidenteUrbano::IncidenteUrbano;
    TipoIncidente tipo() const override;
};

class IncendioForestal final : public IncidenteUrbano {
public:
    IncendioForestal(const ContextoIncidente& datos, double hectareas, double tasa, double direccion);
    TipoIncidente tipo() const override;
    void evolucionar(double segundos, double factorClima, double viento, double direccion) override;
    double carga() const override;
    double hectareas() const;
    double direccion() const;
private:
    double hectareas_;
    double tasa_;
    double direccion_;
};

class SismoTerremoto final : public IncidenteUrbano {
public:
    SismoTerremoto(const ContextoIncidente& datos, double magnitud, double profundidad);
    TipoIncidente tipo() const override;
    std::vector<ContextoIncidente> eventosSecundarios(bool replica = false) const;
    double magnitud() const;
    double profundidad() const;
private:
    double magnitud_;
    double profundidad_;
};

class IncidenteFactory {
public:
    virtual ~IncidenteFactory() = default;
    virtual std::unique_ptr<IncidenteUrbano> crear(const ContextoIncidente& datos) const = 0;
};

class CreadorUrbano final : public IncidenteFactory {
public:
    std::unique_ptr<IncidenteUrbano> crear(const ContextoIncidente& datos) const override;
};
class CreadorAccidente final : public IncidenteFactory {
public:
    std::unique_ptr<IncidenteUrbano> crear(const ContextoIncidente& datos) const override;
};
class CreadorEmergenciaMedica final : public IncidenteFactory {
public:
    std::unique_ptr<IncidenteUrbano> crear(const ContextoIncidente& datos) const override;
};
class CreadorIncendioForestal final : public IncidenteFactory {
public:
    explicit CreadorIncendioForestal(double direccion = 35);
    std::unique_ptr<IncidenteUrbano> crear(const ContextoIncidente& datos) const override;
private:
    double direccion_;
};
class CreadorSismo final : public IncidenteFactory {
public:
    explicit CreadorSismo(double magnitud = 7.4, double profundidad = 24);
    std::unique_ptr<IncidenteUrbano> crear(const ContextoIncidente& datos) const override;
private:
    double magnitud_;
    double profundidad_;
};

struct CondicionVial { double velocidad; double congestion; };
struct CondicionClimatica { double propagacion; double viento; double direccion; };
struct RiesgoOperativo { double intervalo; double forestal; double sismico; double replica; };
struct Condiciones {
    CondicionVial vial;
    CondicionClimatica clima;
    RiesgoOperativo riesgo;
};

class EscenarioUrbanoFactory {
public:
    virtual ~EscenarioUrbanoFactory() = default;
    virtual CondicionVial crearTrafico() const = 0;
    virtual CondicionClimatica crearClima() const = 0;
    virtual RiesgoOperativo crearRiesgo() const = 0;
    Condiciones crearFamilia() const;
};

class FabricaTemporadaVientos final : public EscenarioUrbanoFactory {
public:
    CondicionVial crearTrafico() const override;
    CondicionClimatica crearClima() const override;
    RiesgoOperativo crearRiesgo() const override;
};
class FabricaEnjambreSismico final : public EscenarioUrbanoFactory {
public:
    CondicionVial crearTrafico() const override;
    CondicionClimatica crearClima() const override;
    RiesgoOperativo crearRiesgo() const override;
};

enum class Escenario { EscenarioTemporadaSeca, EscenarioEnjambreSismico };
std::string nombre(Escenario escenario);

template <typename T>
concept Priorizable = std::copy_constructible<T> && requires(const T& a, const T& b) {
    { a < b } -> std::convertible_to<bool>;
};

template <Priorizable T>
class ColaPrioridad {
public:
    void insertar(const T& elemento) { cola_.push(elemento); }
    bool vacia() const { return cola_.empty(); }
    T extraer() {
        T primero = cola_.top();
        cola_.pop();
        return primero;
    }
private:
    std::priority_queue<T> cola_;
};

struct Registro {
    double instante;
    std::string mensaje;
};
std::ostream& operator<<(std::ostream& salida, const Registro& registro);
