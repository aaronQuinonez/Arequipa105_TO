#include "dominio.h"

#include <array>
#include <iomanip>
#include <ostream>
#include <stdexcept>

double distancia(Punto a, Punto b, Metrica metrica) {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    if (metrica == Metrica::Manhattan) return std::abs(dx) + std::abs(dy);
    return std::hypot(dx, dy);
}

const std::vector<Distrito>& distritos() {
    static const std::vector<Distrito> mapa = {
        {"Centro Histórico", {50, 55}, 3, 1.30, false},
        {"Yanahuara", {42, 46}, 2, 1.10, false},
        {"Cerro Colorado", {24, 35}, 2, 1.04, false},
        {"Paucarpata", {73, 66}, 3, 1.20, false},
        {"Cayma", {39, 23}, 3, 0.92, true},
        {"Alto Selva Alegre", {64, 36}, 3, 1.07, true},
        {"Chiguata", {86, 41}, 2, 0.87, true},
        {"Bustamante y Rivero", {57, 76}, 2, 1.12, false},
        {"Sachaca", {29, 67}, 2, 0.94, false},
        {"Socabaya", {59, 88}, 2, 0.97, false},
        {"Chachani", {22, 12}, 2, 0.86, true},
    };
    return mapa;
}

std::string nombre(TipoUnidad tipo) {
    static const std::array<const char*, 9> nombres{
        "Patrulla", "Ambulancia UCI", "Bomberos Forestales", "Rescate USAR", "Cisterna",
        "Dron Térmico", "Unidad Canina K9", "Maquinaria", "Guardaparques / SERFOR"
    };
    return nombres.at(static_cast<std::size_t>(tipo));
}

std::string nombre(EstadoIncidente estado) {
    static const std::array<const char*, 4> nombres{"Pendiente", "En ruta", "En atención", "Resuelto"};
    return nombres.at(static_cast<std::size_t>(estado));
}

std::string nombre(EstadoUnidad estado) {
    static const std::array<const char*, 4> nombres{"Disponible", "En ruta", "En sitio", "Retorno"};
    return nombres.at(static_cast<std::size_t>(estado));
}

Recursos Recursos::operator+(const Recursos& otro) const {
    return {personal + otro.personal, agua + otro.agua, capacidad + otro.capacidad};
}

std::unique_ptr<Unidad> Unidad::clone() const {
    return std::make_unique<Unidad>(*this);
}

CatalogoUnidades::CatalogoUnidades() {
    const Unidad unidades[] = {
        {TipoUnidad::Patrulla, {2, 0, 3}, 8.8, 0.21, 0, 0, {}},
        {TipoUnidad::Ambulancia, {3, 0, 6}, 8.0, 0.27, 0, 0, {}},
        {TipoUnidad::Bomberos, {5, 900, 8}, 6.7, 0.39, 0, 0, {}},
        {TipoUnidad::Rescate, {5, 0, 9}, 7.2, 0.32, 0, 0, {}},
        {TipoUnidad::Cisterna, {2, 8000, 8}, 5.8, 0.48, 0, 0, {}},
        {TipoUnidad::Drone, {1, 0, 4}, 13.0, 0.08, 0, 0, {}},
        {TipoUnidad::Canina, {2, 0, 5}, 8.2, 0.22, 0, 0, {}},
        {TipoUnidad::Maquinaria, {2, 0, 7}, 5.4, 0.47, 0, 0, {}},
        {TipoUnidad::Serfor, {3, 400, 6}, 7.5, 0.28, 0, 0, {}}
    };
    for (const auto& unidad : unidades) prototipos_.push_back(std::make_unique<Unidad>(unidad));
}

std::shared_ptr<Unidad> CatalogoUnidades::clonar(TipoUnidad tipo, int id, int distrito) const {
    auto copia = prototipos_.at(static_cast<std::size_t>(tipo))->clone();
    copia->id = id;
    copia->distritoBase = distrito;
    copia->posicion = distritos().at(static_cast<std::size_t>(distrito)).centro;
    return std::shared_ptr<Unidad>(std::move(copia));
}

BrigadaBuilder::BrigadaBuilder(std::string nombre) : brigada_{std::move(nombre), {}, {}} {}

BrigadaBuilder& BrigadaBuilder::agregar(std::shared_ptr<Unidad> unidad) {
    brigada_.recursos = brigada_.recursos + unidad->recursos;
    brigada_.unidades.push_back(std::move(unidad));
    return *this;
}

BrigadaRespuesta BrigadaBuilder::construir() && {
    return std::move(brigada_);
}

std::vector<TipoUnidad> DirectorDespacho::requisitos(Perfil perfil) {
    switch (perfil) {
    case Perfil::USAR: return {TipoUnidad::Rescate, TipoUnidad::Canina, TipoUnidad::Maquinaria, TipoUnidad::Ambulancia};
    case Perfil::Forestal: return {TipoUnidad::Bomberos, TipoUnidad::Serfor, TipoUnidad::Cisterna, TipoUnidad::Drone};
    case Perfil::Urbana: return {TipoUnidad::Patrulla, TipoUnidad::Ambulancia};
    case Perfil::Medica: return {TipoUnidad::Ambulancia};
    case Perfil::Personalizada: return {};
    }
    return {};
}

std::string DirectorDespacho::nombrePerfil(Perfil perfil) {
    switch (perfil) {
    case Perfil::USAR: return "Brigada USAR";
    case Perfil::Forestal: return "Fuerza de Tarea Forestal";
    case Perfil::Urbana: return "Respuesta urbana";
    case Perfil::Medica: return "Respuesta médica";
    case Perfil::Personalizada: return "Brigada personalizada";
    }
    return {};
}

BrigadaRespuesta DirectorDespacho::construir(Perfil perfil, const std::vector<std::shared_ptr<Unidad>>& unidades) const {
    BrigadaBuilder builder(nombrePerfil(perfil));
    for (const auto& unidad : unidades) builder.agregar(unidad);
    return std::move(builder).construir();
}

IncidenteUrbano::IncidenteUrbano(const ContextoIncidente& contexto) : datos(contexto) {}
TipoIncidente IncidenteUrbano::tipo() const { return TipoIncidente::Urbano; }
void IncidenteUrbano::evolucionar(double, double, double, double) {}
double IncidenteUrbano::carga() const { return 10 + 6 * datos.severidad; }
int IncidenteUrbano::vulnerabilidad() const { return distritos().at(datos.distrito).vulnerabilidad; }

double IncidenteUrbano::prioridad(double ahora) const {
    const double transcurrido = std::max(0.0, ahora - datos.instante);
    return datos.severidad * 0.5 + vulnerabilidad() * 0.3 + std::log(transcurrido + 1) * 0.2;
}

bool IncidenteUrbano::operator<(const IncidenteUrbano& otro) const {
    const double izquierda = prioridad(datos.instante + edad);
    const double derecha = otro.prioridad(otro.datos.instante + otro.edad);
    if (izquierda != derecha) return izquierda < derecha;
    return id > otro.id;
}

TipoIncidente AccidenteTransito::tipo() const { return TipoIncidente::Transito; }
double AccidenteTransito::carga() const { return IncidenteUrbano::carga() + 4; }
TipoIncidente EmergenciaMedica::tipo() const { return TipoIncidente::Medico; }

IncendioForestal::IncendioForestal(const ContextoIncidente& contexto, double hectareas, double tasa, double direccion)
    : IncidenteUrbano(contexto), hectareas_(hectareas), tasa_(tasa), direccion_(direccion) {}
TipoIncidente IncendioForestal::tipo() const { return TipoIncidente::Forestal; }
void IncendioForestal::evolucionar(double segundos, double factorClima, double viento, double direccion) {
    direccion_ = direccion;
    const double atenuacion = estado == EstadoIncidente::Atencion ? 0.28 : 1.0;
    hectareas_ += segundos * tasa_ * factorClima * (1 + viento / 35) * atenuacion;
    datos.severidad = std::max(datos.severidad, std::clamp(static_cast<int>(hectareas_ / 2) + 2, 1, 5));
}
double IncendioForestal::carga() const { return IncidenteUrbano::carga() + std::min(hectareas_, 100.0) * 2; }
double IncendioForestal::hectareas() const { return hectareas_; }
double IncendioForestal::direccion() const { return direccion_; }

SismoTerremoto::SismoTerremoto(const ContextoIncidente& contexto, double magnitud, double profundidad)
    : IncidenteUrbano(contexto), magnitud_(magnitud), profundidad_(profundidad) {}
TipoIncidente SismoTerremoto::tipo() const { return TipoIncidente::Sismo; }
double SismoTerremoto::magnitud() const { return magnitud_; }
double SismoTerremoto::profundidad() const { return profundidad_; }

std::vector<ContextoIncidente> SismoTerremoto::eventosSecundarios(bool replica) const {
    static const std::array<int, 5> zonas{0, 4, 3, 1, 5};
    static const std::array<const char*, 5> danos{
        "Colapso estructural", "Incendio en ladera", "Colisión múltiple", "Fuga de gas", "Emergencia médica"
    };
    std::vector<ContextoIncidente> eventos;
    const std::size_t cantidad = magnitud_ >= 7.0 && !replica ? 5 : 4;
    const int ajuste = magnitud_ - profundidad_ / 100.0 >= 6.8 ? 1 : 0;
    for (std::size_t i = 0; i < cantidad; ++i) {
        const int zona = zonas.at(i);
        Punto punto = distritos().at(zona).centro;
        punto.x += replica ? 3.2 : -2.2;
        punto.y += replica ? 2.7 : 1.8;
        eventos.push_back({zona, punto, std::clamp(3 + ajuste + (i == 0), 1, 5), datos.instante, danos.at(i), id});
    }
    return eventos;
}

std::unique_ptr<IncidenteUrbano> CreadorUrbano::crear(const ContextoIncidente& datos) const {
    return std::make_unique<IncidenteUrbano>(datos);
}
std::unique_ptr<IncidenteUrbano> CreadorAccidente::crear(const ContextoIncidente& datos) const {
    return std::make_unique<AccidenteTransito>(datos);
}
std::unique_ptr<IncidenteUrbano> CreadorEmergenciaMedica::crear(const ContextoIncidente& datos) const {
    return std::make_unique<EmergenciaMedica>(datos);
}
CreadorIncendioForestal::CreadorIncendioForestal(double direccion) : direccion_(direccion) {}
std::unique_ptr<IncidenteUrbano> CreadorIncendioForestal::crear(
    const ContextoIncidente& datos) const {
    return std::make_unique<IncendioForestal>(datos, 1.6, 0.045, direccion_);
}
CreadorSismo::CreadorSismo(double magnitud, double profundidad)
    : magnitud_(magnitud), profundidad_(profundidad) {}
std::unique_ptr<IncidenteUrbano> CreadorSismo::crear(
    const ContextoIncidente& datos) const {
    return std::make_unique<SismoTerremoto>(datos, magnitud_, profundidad_);
}

Condiciones EscenarioUrbanoFactory::crearFamilia() const {
    return {crearTrafico(), crearClima(), crearRiesgo()};
}
CondicionVial FabricaTemporadaVientos::crearTrafico() const { return {1.05, 1.0}; }
CondicionClimatica FabricaTemporadaVientos::crearClima() const { return {1.50, 32, 38}; }
RiesgoOperativo FabricaTemporadaVientos::crearRiesgo() const { return {36, 0.56, 0.05, 0.14}; }
CondicionVial FabricaEnjambreSismico::crearTrafico() const { return {0.78, 1.28}; }
CondicionClimatica FabricaEnjambreSismico::crearClima() const { return {0.93, 17, 68}; }
RiesgoOperativo FabricaEnjambreSismico::crearRiesgo() const { return {30, 0.13, 0.26, 0.66}; }

std::string nombre(Escenario escenario) {
    return escenario == Escenario::EscenarioTemporadaSeca ? "Temporada seca" : "Enjambre sísmico";
}

std::ostream& operator<<(std::ostream& salida, const Registro& registro) {
    const auto banderas = salida.flags();
    const auto precision = salida.precision();
    salida << "[+" << std::fixed << std::setprecision(1) << registro.instante << " s] " << registro.mensaje;
    salida.flags(banderas);
    salida.precision(precision);
    return salida;
}
