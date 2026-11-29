#include "central.h"

#include <array>
#include <iomanip>
#include <iterator>
#include <set>
#include <sstream>
#include <system_error>

namespace {
constexpr double presupuestoInicial = 720.0;

struct ReferenciaPrioridad {
    const IncidenteUrbano* incidente;
    bool operator<(const ReferenciaPrioridad& otra) const {
        return *incidente < *otra.incidente;
    }
};

const char* tipoTexto(TipoIncidente tipo) {
    switch (tipo) {
    case TipoIncidente::Urbano: return "Urbano";
    case TipoIncidente::Transito: return "Tránsito";
    case TipoIncidente::Medico: return "Médico";
    case TipoIncidente::Forestal: return "Forestal";
    case TipoIncidente::Sismo: return "Sismo";
    }
    return "";
}

double mover(Punto& posicion, Punto destino, double paso, Metrica ruta) {
    const double recorrido = std::min(paso, distancia(posicion, destino, ruta));
    if (recorrido <= 0) return 0;
    if (ruta == Metrica::Euclidiana) {
        const double proporcion = recorrido / distancia(posicion, destino, ruta);
        posicion.x += (destino.x - posicion.x) * proporcion;
        posicion.y += (destino.y - posicion.y) * proporcion;
    } else {
        const double dx = destino.x - posicion.x;
        const double horizontal = std::min(std::abs(dx), recorrido);
        posicion.x += std::copysign(horizontal, dx);
        posicion.y += std::copysign(recorrido - horizontal, destino.y - posicion.y);
    }
    return recorrido;
}
}

CentralComando105& CentralComando105::instancia() {
    static std::once_flag inicio;
    static std::unique_ptr<CentralComando105> central;
    std::call_once(inicio, [] { central.reset(new CentralComando105); });
    return *central;
}

void CentralComando105::aplicarEscenario(Escenario escenario) {
    escenario_ = escenario;
    if (escenario == Escenario::EscenarioTemporadaSeca)
        condiciones_ = FabricaTemporadaVientos().crearFamilia();
    else
        condiciones_ = FabricaEnjambreSismico().crearFamilia();
    siguiente_ = segundos_ + condiciones_.riesgo.intervalo;
}

void CentralComando105::reiniciar(Escenario escenario) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    segundos_ = 0;
    libre_ = presupuestoInicial;
    reservado_ = consumido_ = 0;
    resueltos_ = sismos_ = 0;
    flota_.clear();
    incidentes_.clear();
    brigadas_.clear();
    misiones_.clear();
    historial_.clear();
    replicas_.clear();
    azar_.seed(105);
    aplicarEscenario(escenario);

    constexpr std::array<int, 9> bases{2, 7, 4, 0, 2, 6, 1, 3, 5};
    for (std::size_t i = 0; i < bases.size(); ++i) {
        flota_.push_back(catalogo_.clonar(static_cast<TipoUnidad>(i), static_cast<int>(i + 1), bases[i]));
    }
    flota_.push_back(catalogo_.clonar(TipoUnidad::Patrulla, 10, 8));
    flota_.push_back(catalogo_.clonar(TipoUnidad::Ambulancia, 11, 0));
    registrar("Turno iniciado | " + nombre(escenario) + " | 11 unidades | 720 L");
    alta(CreadorAccidente{}, {7, {55, 78}, 2, 0, "Colisión en avenida"});
    if (escenario == Escenario::EscenarioTemporadaSeca)
        alta(CreadorIncendioForestal{condiciones_.clima.direccion}, {10, {24, 15}, 3, 0, "Foco forestal en Chachani"});
    else
        alta(CreadorEmergenciaMedica{}, {1, {44, 44}, 3, 0, "Emergencia médica en Yanahuara"});
}

void CentralComando105::cambiarEscenario(Escenario escenario) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    if (escenario == escenario_) return;
    aplicarEscenario(escenario);
    registrar("Escenario operativo | " + nombre(escenario));
}

void CentralComando105::ajustarViento(double kmh) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    condiciones_.clima.viento = std::clamp(kmh, 0.0, 65.0);
    registrar("Viento ajustado a " + std::to_string(static_cast<int>(condiciones_.clima.viento)) + " km/h");
}

void CentralComando105::registrar(std::string mensaje) {
    historial_.push_back({segundos_, std::move(mensaje)});
}

int CentralComando105::alta(const IncidenteFactory& creador, ContextoIncidente contexto) {
    auto incidente = creador.crear(contexto);
    incidente->id = static_cast<int>(incidentes_.size() + 1);
    const int id = incidente->id;
    registrar("INC-" + std::to_string(id) + " | " + contexto.detalle + " | " +
              distritos().at(contexto.distrito).nombre +
              (contexto.origen ? " | origen INC-" + std::to_string(contexto.origen) : ""));
    incidentes_.push_back(std::move(incidente));
    return id;
}

int CentralComando105::clonar(TipoUnidad tipo, int distrito) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    const int id = static_cast<int>(flota_.size() + 1);
    flota_.push_back(catalogo_.clonar(tipo, id, distrito));
    registrar("Clon U-" + std::to_string(id) + " | " + nombre(tipo) + " | " + distritos().at(distrito).nombre);
    return id;
}

int CentralComando105::detonarSismo() {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    return generarSismo(7.4, 2);
}

int CentralComando105::generarSismo(double magnitud, int distrito, int origen) {
    std::ostringstream detalle;
    detalle << std::fixed << std::setprecision(1)
            << (origen ? "Réplica M " : "Sismo M ") << magnitud << " · 24 km";
    const int id = alta(CreadorSismo{magnitud, 24}, {distrito, distritos().at(distrito).centro, 5,
                                                    segundos_, detalle.str(), origen});
    auto& sismo = static_cast<SismoTerremoto&>(*incidentes_.back());
    const auto secundarios = sismo.eventosSecundarios(origen != 0);
    sismo.estado = EstadoIncidente::Resuelto;
    sismo.resueltoEn = segundos_;
    ++sismos_;

    const CreadorUrbano urbano;
    const CreadorAccidente transito;
    const CreadorIncendioForestal forestal(condiciones_.clima.direccion);
    const CreadorEmergenciaMedica medico;
    const std::array<const IncidenteFactory*, 5> creadores{&urbano, &forestal, &transito, &urbano, &medico};
    for (std::size_t i = 0; i < secundarios.size(); ++i) alta(*creadores[i], secundarios[i]);
    registrar("INC-" + std::to_string(id) + " | Cascada de " + std::to_string(secundarios.size()) + " emergencias");

    if (!origen && std::bernoulli_distribution(condiciones_.riesgo.replica)(azar_)) {
        replicas_.push_back({segundos_ + 22, id});
        registrar("Réplica programada vinculada a INC-" + std::to_string(id));
    }
    return id;
}

void CentralComando105::generarIncidente() {
    const double evento = std::uniform_real_distribution<double>(0, 1)(azar_);
    const int zona = std::uniform_int_distribution<int>(0, static_cast<int>(distritos().size() - 1))(azar_);
    if (evento < condiciones_.riesgo.sismico) {
        generarSismo(6.4, zona);
    } else if (evento < condiciones_.riesgo.sismico + condiciones_.riesgo.forestal) {
        constexpr std::array<int, 4> laderas{4, 5, 6, 10};
        const int ladera = laderas[std::uniform_int_distribution<int>(0, 3)(azar_)];
        alta(CreadorIncendioForestal{condiciones_.clima.direccion},
             {ladera, distritos().at(ladera).centro, 3, segundos_, "Foco forestal periurbano"});
    } else if (evento < 0.83) {
        alta(CreadorAccidente{}, {zona, distritos().at(zona).centro, 2, segundos_, "Accidente de tránsito"});
    } else {
        alta(CreadorEmergenciaMedica{}, {zona, distritos().at(zona).centro, 3, segundos_, "Emergencia médica"});
    }
}

ResultadoDespacho CentralComando105::despachar(const SolicitudDespacho& solicitud,
                                               const std::function<void(int)>& prepararUnidad) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    if (solicitud.incidente <= 0 || static_cast<std::size_t>(solicitud.incidente) > incidentes_.size())
        return {"Selecciona una emergencia pendiente.", {}};
    auto& incidente = *incidentes_.at(solicitud.incidente - 1);
    if (incidente.estado != EstadoIncidente::Pendiente) return {"La emergencia ya está asignada.", {}};
    const auto tipos = solicitud.perfil == Perfil::Personalizada ? solicitud.componentes
                                                                : DirectorDespacho::requisitos(solicitud.perfil);
    if (tipos.empty()) return {"Añade al menos un componente a la brigada.", {}};

    std::vector<std::shared_ptr<Unidad>> seleccion;
    std::set<int> ids;
    double estimado = 0;
    for (const auto tipo : tipos) {
        std::vector<std::shared_ptr<Unidad>> disponibles;
        std::copy_if(flota_.begin(), flota_.end(), std::back_inserter(disponibles), [&](const auto& unidad) {
            return unidad->tipo == tipo && unidad->estado == EstadoUnidad::Disponible && !ids.contains(unidad->id);
        });
        if (disponibles.empty()) return {"Sin unidad disponible: " + nombre(tipo), {}};
        const auto proximidad = [&](const auto& unidad) {
            return distancia(unidad->posicion, incidente.datos.posicion, solicitud.metrica);
        };
        const auto mejor = *std::min_element(disponibles.begin(), disponibles.end(), [&](const auto& a, const auto& b) {
            return proximidad(a) < proximidad(b);
        });
        seleccion.push_back(mejor);
        ids.insert(mejor->id);
        const auto ruta = mejor->tipo == TipoUnidad::Drone ? Metrica::Euclidiana : solicitud.metrica;
        estimado += 2 * distancia(mejor->posicion, incidente.datos.posicion, ruta) * mejor->consumo;
    }
    if (estimado > libre_) return {"Combustible insuficiente para ida y retorno.", {}};

    try {
        for (const auto& unidad : seleccion) prepararUnidad(unidad->id);
    } catch (const std::system_error&) {
        return {"No se pudo iniciar un hilo de unidad. Vuelve a intentar el despacho.", {}};
    }

    auto brigada = DirectorDespacho{}.construir(solicitud.perfil, seleccion);
    ResultadoDespacho resultado{brigada.nombre + " → INC-" + std::to_string(incidente.id), {}};
    for (const auto& unidad : brigada.unidades) {
        const auto ruta = unidad->tipo == TipoUnidad::Drone ? Metrica::Euclidiana : solicitud.metrica;
        const double reserva = 2 * distancia(unidad->posicion, incidente.datos.posicion, ruta) * unidad->consumo;
        misiones_.emplace(unidad->id, Mision{incidente.id, ruta, reserva, segundos_});
        unidad->estado = EstadoUnidad::EnRuta;
        resultado.unidades.push_back(unidad->id);
        libre_ -= reserva;
        reservado_ += reserva;
    }
    brigadas_.emplace(incidente.id, std::move(brigada));
    incidente.estado = EstadoIncidente::EnRuta;
    registrar("Despacho | " + resultado.mensaje + " | " + std::to_string(resultado.unidades.size()) + " unidades");
    return resultado;
}

void CentralComando105::avanzarReloj(double segundos) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    segundos_ += segundos;
    for (auto& incidente : incidentes_) {
        if (incidente->estado != EstadoIncidente::Resuelto)
            incidente->edad = segundos_ - incidente->datos.instante;
    }
    if (segundos_ >= siguiente_) {
        siguiente_ += condiciones_.riesgo.intervalo;
        generarIncidente();
    }
    std::erase_if(replicas_, [&](const Replica& replica) {
        if (segundos_ < replica.instante) return false;
        generarSismo(5.8, 4, replica.origen);
        return true;
    });
}

void CentralComando105::propagarIncendios(double& ultimo) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    for (auto& incidente : incidentes_) {
        if (incidente->tipo() != TipoIncidente::Forestal || incidente->estado == EstadoIncidente::Resuelto) continue;
        const double dt = segundos_ - std::max(ultimo, incidente->datos.instante);
        if (dt > 0) {
            const int anterior = incidente->datos.severidad;
            incidente->evolucionar(dt, condiciones_.clima.propagacion, condiciones_.clima.viento, condiciones_.clima.direccion);
            if (incidente->datos.severidad > anterior)
                registrar("INC-" + std::to_string(incidente->id) + " | Propagación forestal | severidad " +
                          std::to_string(incidente->datos.severidad));
        }
    }
    ultimo = segundos_;
}

double CentralComando105::velocidad(const Unidad& unidad, int distrito) const {
    if (unidad.tipo == TipoUnidad::Drone) return unidad.velocidad;
    const auto& vial = condiciones_.vial;
    return unidad.velocidad * vial.velocidad / (vial.congestion * distritos().at(distrito).trafico);
}

void CentralComando105::moverUnidad(int id) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    auto iterador = misiones_.find(id);
    if (iterador == misiones_.end()) return;

    auto& mision = iterador->second;
    const double dt = segundos_ - mision.instanteMovimiento;
    mision.instanteMovimiento = segundos_;
    if (dt <= 0) return;
    auto& unidad = *flota_.at(id - 1);
    if (unidad.estado == EstadoUnidad::EnSitio) return;
    const auto& incidente = *incidentes_.at(mision.incidente - 1);
    const bool retorno = unidad.estado == EstadoUnidad::Retorno;
    const int distrito = retorno ? unidad.distritoBase : incidente.datos.distrito;
    const Punto destino = retorno ? distritos().at(distrito).centro : incidente.datos.posicion;
    const double recorrido = mover(unidad.posicion, destino, velocidad(unidad, distrito) * dt, mision.ruta);
    const double consumo = std::min(mision.reserva, recorrido * unidad.consumo);
    mision.reserva -= consumo;
    reservado_ -= consumo;
    consumido_ += consumo;
    if (distancia(unidad.posicion, destino, mision.ruta) > 0.0001) return;

    unidad.posicion = destino;
    if (retorno) {
        unidad.estado = EstadoUnidad::Disponible;
        libre_ += mision.reserva;
        reservado_ -= mision.reserva;
        misiones_.erase(iterador);
        registrar("U-" + std::to_string(id) + " | Disponible en base " + distritos().at(distrito).nombre);
        if (misiones_.empty()) reservado_ = 0;
    } else {
        unidad.estado = EstadoUnidad::EnSitio;
        registrar("U-" + std::to_string(id) + " | Llegada a INC-" + std::to_string(incidente.id));
    }
}

void CentralComando105::resolverIncidentes(double& ultimo) {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    const double dt = segundos_ - ultimo;
    ultimo = segundos_;
    if (dt <= 0) return;

    for (auto iterador = brigadas_.begin(); iterador != brigadas_.end();) {
        auto& incidente = *incidentes_.at(iterador->first - 1);
        const auto& brigada = iterador->second;
        if (incidente.estado == EstadoIncidente::EnRuta) {
            const bool llegaron = std::all_of(brigada.unidades.begin(), brigada.unidades.end(), [](const auto& unidad) {
                return unidad->estado == EstadoUnidad::EnSitio;
            });
            if (llegaron) {
                incidente.estado = EstadoIncidente::Atencion;
                registrar("INC-" + std::to_string(incidente.id) + " | Brigada en atención");
            }
            ++iterador;
            continue;
        }

        double eficacia = 0.7 + brigada.recursos.capacidad * 0.18 + brigada.recursos.personal * 0.08;
        if (incidente.tipo() == TipoIncidente::Forestal) eficacia += brigada.recursos.agua / 1300.0;
        incidente.progreso = std::min(1.0, incidente.progreso + dt * eficacia / incidente.carga());
        if (incidente.progreso < 1.0) {
            ++iterador;
            continue;
        }
        incidente.estado = EstadoIncidente::Resuelto;
        incidente.resueltoEn = segundos_;
        ++resueltos_;
        for (const auto& unidad : brigada.unidades) {
            unidad->estado = EstadoUnidad::Retorno;
            misiones_.at(unidad->id).instanteMovimiento = segundos_;
        }
        registrar("INC-" + std::to_string(incidente.id) + " | Resuelto | Brigada de retorno");
        iterador = brigadas_.erase(iterador);
    }
}

VistaCentral CentralComando105::instantanea() const {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    VistaCentral vista{escenario_, condiciones_, segundos_, libre_, reservado_, consumido_, resueltos_, sismos_,
                       {}, {}, {}, {}, {}, historial_.size()};
    for (const auto& unidad : flota_) vista.unidades.push_back(*unidad);
    for (const auto& [id, mision] : misiones_) vista.rutas.emplace(id, mision.ruta);
    for (const auto& [id, brigada] : brigadas_) {
        VistaBrigada copia{brigada.nombre, id, brigada.recursos, {}};
        for (const auto& unidad : brigada.unidades) copia.unidades.push_back(unidad->id);
        vista.brigadas.push_back(std::move(copia));
    }

    ColaPrioridad<ReferenciaPrioridad> cola;
    for (const auto& incidente : incidentes_) {
        const bool reciente = segundos_ - incidente->resueltoEn <= (incidente->tipo() == TipoIncidente::Sismo ? 12 : 3);
        if (incidente->estado != EstadoIncidente::Resuelto || reciente) cola.insertar({incidente.get()});
    }
    while (!cola.vacia()) {
        const auto& incidente = *cola.extraer().incidente;
        VistaIncidente entrada{incidente.id, incidente.datos, incidente.tipo(), incidente.estado,
                               incidente.prioridad(incidente.datos.instante + incidente.edad), incidente.progreso,
                               0, 0, {}, {}};
        if (incidente.tipo() == TipoIncidente::Forestal) {
            const auto& incendio = static_cast<const IncendioForestal&>(incidente);
            entrada.hectareas = incendio.hectareas();
            entrada.direccion = incendio.direccion();
        }
        if (incidente.estado == EstadoIncidente::Pendiente) {
            for (const auto& unidad : flota_) {
                if (unidad->estado != EstadoUnidad::Disponible) continue;
                const double e = distancia(unidad->posicion, incidente.datos.posicion, Metrica::Euclidiana);
                const double m = distancia(unidad->posicion, incidente.datos.posicion, Metrica::Manhattan);
                if (!entrada.euclidiana || e < *entrada.euclidiana) entrada.euclidiana = e;
                if (!entrada.manhattan || m < *entrada.manhattan) entrada.manhattan = m;
            }
        }
        vista.incidentes.push_back(std::move(entrada));
    }
    const std::size_t inicio = historial_.size() > 150 ? historial_.size() - 150 : 0;
    for (std::size_t i = inicio; i < historial_.size(); ++i) {
        std::ostringstream linea;
        linea << historial_[i];
        vista.telemetria.push_back(linea.str());
    }
    return vista;
}

std::string CentralComando105::reporte() const {
    const std::lock_guard<std::mutex> bloqueo(mtxCentral);
    std::ostringstream salida;
    salida << std::fixed << std::setprecision(2)
           << "AREQUIPA 105 | REPORTE DE OPERACIONES\n"
           << "Escenario: " << nombre(escenario_) << " | Tiempo simulado: " << segundos_ << " s\n"
           << "Combustible inicial: " << presupuestoInicial << " L | Disponible: " << libre_
           << " L | Reservado: " << reservado_ << " L | Consumido: " << consumido_ << " L\n"
           << "Incidentes atendidos: " << resueltos_ << " | Epicentros registrados: " << sismos_ << "\n\n"
           << "INCIDENTES\n";
    for (const auto& incidente : incidentes_) {
        salida << "INC-" << incidente->id << " | " << tipoTexto(incidente->tipo()) << " | " << incidente->datos.detalle
               << " | " << distritos().at(incidente->datos.distrito).nombre << " | " << nombre(incidente->estado);
        if (incidente->datos.origen) salida << " | Origen INC-" << incidente->datos.origen;
        salida << '\n';
    }
    salida << "\nFLOTA\n";
    for (const auto& unidad : flota_)
        salida << "U-" << unidad->id << " | " << nombre(unidad->tipo) << " | " << nombre(unidad->estado)
               << " | Base: " << distritos().at(unidad->distritoBase).nombre << '\n';
    salida << "\nTELEMETRÍA\n";
    for (const auto& registro : historial_) salida << registro << '\n';
    return salida.str();
}

Perfil perfilRecomendado(const VistaIncidente& incidente) {
    if (incidente.tipo == TipoIncidente::Forestal) return Perfil::Forestal;
    if (incidente.tipo == TipoIncidente::Medico) return Perfil::Medica;
    if (incidente.datos.detalle == "Colapso estructural") return Perfil::USAR;
    return Perfil::Urbana;
}
