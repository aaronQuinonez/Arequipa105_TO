#include "ventana.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QToolTip>
#include <QUuid>
#include <QVBoxLayout>

#include <array>
#include <filesystem>

namespace {
QString q(const std::string& cadena) { return QString::fromStdString(cadena); }

QLabel* etiqueta(const QString& texto, const char* estilo = "meta") {
    auto* control = new QLabel(texto);
    control->setObjectName(QString::fromLatin1(estilo));
    return control;
}

QFrame* panel() {
    auto* marco = new QFrame;
    marco->setProperty("panel", true);
    return marco;
}

QPushButton* boton(const QString& texto, const char* estilo = "") {
    auto* control = new QPushButton(texto);
    control->setObjectName(QString::fromLatin1(estilo));
    control->setCursor(Qt::PointingHandCursor);
    return control;
}

QColor severidad(int nivel) {
    static const std::array<QColor, 5> valores{
        QColor("#8acbb4"), QColor("#77d6dc"), QColor("#f4d079"), QColor("#f6a477"), QColor("#fc8176")
    };
    return valores.at(nivel - 1);
}

QString valorDistancia(const std::optional<double>& numero) {
    return numero ? QString::number(*numero, 'f', 1) : QStringLiteral("—");
}

enum DatosAlerta { IdAlerta = Qt::UserRole, CabeceraAlerta, DistanciaAlerta, SeveridadAlerta };

class TarjetaAlerta final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {280, 57}; }

    void paint(QPainter* p, const QStyleOptionViewItem& opcion, const QModelIndex& indice) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRectF r = opcion.rect.adjusted(4, 3, -4, -2);
        const bool seleccion = opcion.state.testFlag(QStyle::State_Selected);
        const int nivel = indice.data(SeveridadAlerta).toInt();
        const QColor color = severidad(nivel);
        p->setPen(seleccion ? QColor("#4b8393") : QColor("#24374b"));
        p->setBrush(seleccion ? QColor("#19394b") : QColor("#111f2e"));
        p->drawRoundedRect(r, 6, 6);
        p->setPen(Qt::NoPen);
        p->setBrush(color);
        p->drawRoundedRect(QRectF(r.x() + 4, r.y() + 7, 3, r.height() - 14), 1, 1);
        p->setPen(color);
        p->drawText(QRectF(r.right() - 32, r.top() + 5, 27, 15), Qt::AlignCenter, QString("S%1").arg(nivel));
        QFont f = opcion.font;
        f.setBold(true);
        p->setFont(f);
        p->setPen(QColor("#eaf4fc"));
        const QRectF titulo(r.x() + 14, r.y() + 5, r.width() - 51, 15);
        p->drawText(titulo, Qt::AlignVCenter, QFontMetrics(f).elidedText(indice.data().toString(), Qt::ElideRight, titulo.width()));
        f.setBold(false);
        f.setPointSizeF(std::max(7.0, f.pointSizeF() - 0.8));
        p->setFont(f);
        p->setPen(QColor("#a9c2d4"));
        const QString lineas[] = {indice.data(CabeceraAlerta).toString(), indice.data(DistanciaAlerta).toString()};
        for (int i = 0; i < 2; ++i) {
            const QRectF linea(r.x() + 14, r.y() + 21 + i * 13, r.width() - 19, 13);
            p->drawText(linea, Qt::AlignVCenter, QFontMetrics(f).elidedText(lineas[i], Qt::ElideRight, linea.width()));
        }
        p->restore();
    }
};

QPointF punto(Punto coordenada) { return {coordenada.x, coordenada.y}; }
double producto(QPointF a, QPointF b) { return a.x() * b.x() + a.y() * b.y(); }

QPolygonF celda(const Distrito& zona) {
    QPolygonF poligono;
    poligono << QPointF(3, 20) << QPointF(17, 5) << QPointF(59, 7) << QPointF(90, 21)
             << QPointF(97, 42) << QPointF(93, 70) << QPointF(74, 93) << QPointF(37, 96)
             << QPointF(13, 78) << QPointF(4, 51);
    for (const auto& vecina : distritos()) {
        if (&vecina == &zona) continue;
        const auto mitad = (punto(zona.centro) + punto(vecina.centro)) / 2;
        const auto normal = punto(vecina.centro) - punto(zona.centro);
        QPolygonF recorte;
        for (int i = 0; i < poligono.size(); ++i) {
            const auto a = poligono.at(i);
            const auto b = poligono.at((i + 1) % poligono.size());
            const double da = producto(a - mitad, normal);
            const double db = producto(b - mitad, normal);
            if (da <= 0) recorte << a;
            if ((da <= 0) != (db <= 0)) recorte << a + (b - a) * (da / (da - db));
        }
        poligono = recorte;
    }
    return poligono;
}

Punto desplazamiento(Punto p, double x, double y) { return {p.x + x, p.y + y}; }
}

class MapaTactico final : public QWidget {
public:
    MapaTactico(const VistaCentral& vista, const int& seleccion, std::function<void(int)> alSeleccionar)
        : vista_(vista), seleccion_(seleccion), alSeleccionar_(std::move(alSeleccionar)) {
        setMinimumSize(380, 275);
        setMouseTracking(true);
        setToolTip(QStringLiteral("Mapa esquemático. Haz clic en una alerta para seleccionarla."));
        for (const auto& zona : distritos()) celdas_.push_back(celda(zona));
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath recorte;
        recorte.addRoundedRect(rect().adjusted(0, 0, -1, -1), 8, 8);
        p.setClipPath(recorte);
        p.fillRect(rect(), QColor("#0b1622"));

        const auto t = transformar();
        p.setPen(QColor("#142637"));
        for (int i = 0; i <= 100; i += 5) {
            p.drawLine(t.map(QPointF(i, 0)), t.map(QPointF(i, 100)));
            p.drawLine(t.map(QPointF(0, i)), t.map(QPointF(100, i)));
        }
        for (std::size_t i = 0; i < celdas_.size(); ++i) {
            const auto& zona = distritos().at(i);
            p.setBrush(QColor(zona.periurbano ? "#1a363b" : "#183044"));
            p.setPen(QPen(QColor("#2d5365"), 1));
            p.drawPolygon(t.map(celdas_.at(i)));
        }

        QPainterPath rio;
        rio.moveTo(t.map(QPointF(54, 9)));
        rio.cubicTo(t.map(QPointF(57, 37)), t.map(QPointF(42, 42)), t.map(QPointF(45, 55)));
        rio.cubicTo(t.map(QPointF(43, 65)), t.map(QPointF(34, 65)), t.map(QPointF(37, 91)));
        p.setPen(QPen(QColor("#367c91"), 2.4, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(rio);

        QFont fuente = font();
        fuente.setPixelSize(width() >= 625 ? 11 : 9);
        fuente.setBold(true);
        p.setFont(fuente);
        for (const auto& zona : distritos()) {
            const auto origen = t.map(punto(desplazamiento(zona.centro, 0, -4.4)));
            p.setPen(QColor(zona.periurbano ? "#b6d7ce" : "#b6cbdc"));
            p.drawText(QRectF(origen.x() - 66, origen.y() - 7, 132, 14), Qt::AlignCenter, q(zona.nombre));
        }

        for (const auto& alerta : vista_.incidentes) {
            if (!visible(alerta)) continue;
            if (alerta.tipo != TipoIncidente::Forestal && alerta.tipo != TipoIncidente::Sismo) continue;
            const auto origen = t.map(punto(alerta.datos.posicion));
            if (alerta.tipo == TipoIncidente::Forestal) {
                const double rad = std::clamp(std::sqrt(alerta.hectareas) * 8.0, 12.0, 48.0);
                p.save();
                p.translate(origen);
                p.rotate(alerta.direccion - 90);
                p.setPen(QPen(QColor(240, 148, 70, 155), 1.25, Qt::DashLine));
                p.setBrush(QColor(240, 121, 62, 48));
                p.drawEllipse(QRectF(-rad * 0.48, -rad * 0.58, rad * 1.9, rad * 1.16));
                p.restore();
            } else {
                const double radio = 14 + std::clamp(vista_.segundos - alerta.datos.instante, 0.0, 12.0) * 4;
                p.setPen(QPen(QColor(207, 142, 243, 140), 1, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(origen, radio, radio);
                p.drawEllipse(origen, radio + 13, radio + 13);
            }
        }

        for (const auto& unidad : vista_.unidades) {
            const bool activa = unidad.estado != EstadoUnidad::Disponible;
            const double separacion = static_cast<double>(unidad.id % 5) - 2.0;
            const QPointF pos = t.map(punto(unidad.posicion)) + QPointF(separacion * 3, activa ? 5 : 2);
            if (unidad.estado == EstadoUnidad::EnRuta || unidad.estado == EstadoUnidad::Retorno) {
                const auto brigada = std::find_if(vista_.brigadas.begin(), vista_.brigadas.end(), [&](const auto& item) {
                    return std::find(item.unidades.begin(), item.unidades.end(), unidad.id) != item.unidades.end();
                });
                QPointF destino = t.map(punto(distritos().at(unidad.distritoBase).centro));
                if (brigada != vista_.brigadas.end()) {
                    const auto destinoInc = std::find_if(vista_.incidentes.begin(), vista_.incidentes.end(), [&](const auto& item) {
                        return item.id == brigada->incidente;
                    });
                    if (destinoInc != vista_.incidentes.end()) destino = t.map(punto(destinoInc->datos.posicion));
                }
                p.setPen(QPen(QColor("#377c86"), 1, Qt::DashLine));
                const auto ruta = vista_.rutas.find(unidad.id);
            if (ruta != vista_.rutas.end() && ruta->second == Metrica::Manhattan) {
                const QPointF giro(destino.x(), pos.y());
                p.drawLine(pos, giro);
                p.drawLine(giro, destino);
            } else {
                p.drawLine(pos, destino);
            }
            }
            p.setPen(QPen(QColor("#0b1622"), 1.4));
            p.setBrush(QColor(activa ? "#67e4d7" : "#779ab1"));
            const double radio = activa ? 5 : 3.5;
            p.drawRoundedRect(QRectF(pos.x() - radio, pos.y() - radio, radio * 2, radio * 2), 2, 2);
        }

        for (auto iter = vista_.incidentes.rbegin(); iter != vista_.incidentes.rend(); ++iter) {
            const auto& alerta = *iter;
            if (!visible(alerta)) continue;
            const QPointF pos = t.map(punto(alerta.datos.posicion));
            const QColor color = alerta.tipo == TipoIncidente::Sismo ? QColor("#dfadfc") : severidad(alerta.datos.severidad);
            if (seleccion_ == alerta.id) {
                p.setPen(QPen(QColor("#eaf9ff"), 1.4));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(pos, 13, 13);
            }
            p.setPen(QPen(QColor("#101926"), 1.5));
            p.setBrush(color);
            if (alerta.tipo == TipoIncidente::Sismo) {
                QPolygonF rombo;
                rombo << pos + QPointF(0, -8) << pos + QPointF(8, 0) << pos + QPointF(0, 8) << pos + QPointF(-8, 0);
                p.drawPolygon(rombo);
            } else if (alerta.tipo == TipoIncidente::Forestal) {
                QPolygonF triangulo;
                triangulo << pos + QPointF(0, -8) << pos + QPointF(8, 6) << pos + QPointF(-8, 6);
                p.drawPolygon(triangulo);
            } else {
                p.drawEllipse(pos, 6, 6);
            }
        }

        p.setPen(QColor("#a9c6d8"));
        p.drawText(QRectF(width() - 39, 13, 30, 18), Qt::AlignCenter, "N");
        p.drawLine(QPointF(width() - 24, 33), QPointF(width() - 24, 48));
        p.drawLine(QPointF(width() - 29, 38), QPointF(width() - 24, 32));
        p.drawLine(QPointF(width() - 19, 38), QPointF(width() - 24, 32));
    }

    void mousePressEvent(QMouseEvent* evento) override {
        if (evento->button() != Qt::LeftButton) return;
        if (const auto* alerta = detectar(evento->pos())) alSeleccionar_(alerta->id);
    }

    bool event(QEvent* evento) override {
        if (evento->type() == QEvent::ToolTip) {
            auto* ayuda = static_cast<QHelpEvent*>(evento);
            if (const auto* alerta = detectar(ayuda->pos())) {
                QToolTip::showText(ayuda->globalPos(), QString("INC-%1 · %2\n%3 · (%4, %5)")
                    .arg(alerta->id).arg(q(alerta->datos.detalle), q(distritos().at(alerta->datos.distrito).nombre))
                    .arg(alerta->datos.posicion.x, 0, 'f', 1).arg(alerta->datos.posicion.y, 0, 'f', 1), this);
                return true;
            }
        }
        return QWidget::event(evento);
    }

private:
    bool visible(const VistaIncidente& alerta) const {
        return alerta.estado != EstadoIncidente::Resuelto || alerta.tipo == TipoIncidente::Sismo;
    }

    QTransform transformar() const {
        QTransform t;
        t.translate(16, 5);
        t.scale((width() - 32) / 100.0, (height() - 10) / 100.0);
        return t;
    }

    const VistaIncidente* detectar(QPointF pos) const {
        const auto t = transformar();
        for (const auto& alerta : vista_.incidentes) {
            if (visible(alerta) && QLineF(pos, t.map(punto(alerta.datos.posicion))).length() < 12) return &alerta;
        }
        return nullptr;
    }

    const VistaCentral& vista_;
    const int& seleccion_;
    std::function<void(int)> alSeleccionar_;
    std::vector<QPolygonF> celdas_;
};

VentanaPrincipal::VentanaPrincipal()
    : central_(CentralComando105::instancia()),
      motor_([this] {
          if (refrescoPendiente_.exchange(true)) return;
          QMetaObject::invokeMethod(this, [this] {
              refrescoPendiente_ = false;
              refrescar();
          }, Qt::QueuedConnection);
      }) {
    setWindowTitle("Arequipa 105 | Central de operaciones");
    resize(1320, 820);
    setMinimumSize(900, 650);

    auto* raiz = new QWidget;
    raiz->setObjectName("raiz");
    auto* general = new QVBoxLayout(raiz);
    general->setContentsMargins(16, 12, 16, 10);
    general->setSpacing(10);
    general->addWidget(crearCabecera());
    general->addWidget(crearIndicadores());
    general->addWidget(crearOperaciones(), 1);
    mensaje_ = etiqueta(QString(), "estado");
    general->addWidget(mensaje_);
    setCentralWidget(raiz);

    motor_.reiniciar(Escenario::EscenarioTemporadaSeca);
    refrescar();
    notificar("Selecciona el escenario inicial e inicia la simulación.");
}

VentanaPrincipal::~VentanaPrincipal() {
    motor_.detener();
}

QWidget* VentanaPrincipal::crearCabecera() {
    auto* grupo = panel();
    auto* linea = new QHBoxLayout(grupo);
    linea->setContentsMargins(12, 9, 12, 9);
    linea->setSpacing(7);
    auto* insignia = etiqueta("105", "distintivo");
    insignia->setAlignment(Qt::AlignCenter);
    insignia->setFixedSize(50, 46);
    linea->addWidget(insignia);
    auto* marca = new QVBoxLayout;
    marca->setSpacing(0);
    marca->addWidget(etiqueta("Arequipa 105", "marca"));
    marca->addWidget(etiqueta("CENTRAL DE OPERACIONES"));
    linea->addLayout(marca);
    linea->addStretch();

    escenarios_ = new QComboBox;
    escenarios_->setObjectName("escenario");
    escenarios_->setAccessibleName("Escenario operativo");
    escenarios_->addItem("Temporada seca");
    escenarios_->addItem("Enjambre sísmico");
    auto* escenario = new QVBoxLayout;
    escenario->setSpacing(3);
    auto* nombreEscenario = etiqueta("Escenario operativo");
    nombreEscenario->setBuddy(escenarios_);
    escenario->addWidget(nombreEscenario);
    escenario->addWidget(escenarios_);
    linea->addLayout(escenario);

    iniciar_ = boton("Iniciar simulación", "iniciar");
    iniciar_->setMinimumWidth(132);
    linea->addWidget(iniciar_, 0, Qt::AlignBottom);
    auto* nuevo = boton("Nuevo turno", "reiniciar");
    linea->addWidget(nuevo, 0, Qt::AlignBottom);
    auto* sismo = boton("Sismo de Gran Magnitud", "sismo");
    sismo->setMinimumWidth(198);
    linea->addWidget(sismo, 0, Qt::AlignBottom);

    connect(escenarios_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int indice) {
        const auto escenario = static_cast<Escenario>(indice);
        if (motor_.pausado() && vista_.segundos == 0 && vista_.totalRegistros <= 3 && vista_.sismos == 0) {
            seleccionado_ = 0;
            logsMostrados_ = 0;
            consola_->clear();
            motor_.reiniciar(escenario);
        } else {
            central_.cambiarEscenario(escenario);
        }
        notificar("Escenario aplicado · " + q(nombre(escenario)));
        refrescar();
    });
    connect(iniciar_, &QPushButton::clicked, this, [this] {
        const bool pausa = !motor_.pausado();
        motor_.pausar(pausa);
        notificar(pausa ? "Simulación en pausa." : "Simulación en marcha.");
        refrescar();
    });
    connect(nuevo, &QPushButton::clicked, this, &VentanaPrincipal::reiniciar);
    connect(sismo, &QPushButton::clicked, this, [this] {
        const int id = central_.detonarSismo();
        refrescar();
        const auto colapso = std::find_if(vista_.incidentes.begin(), vista_.incidentes.end(), [id](const auto& alerta) {
            return alerta.datos.origen == id && perfilRecomendado(alerta) == Perfil::USAR;
        });
        if (colapso != vista_.incidentes.end()) seleccionarIncidente(colapso->id);
        notificar(QString("INC-%1 · Sismo M 7.4 · 5 emergencias secundarias").arg(id));
    });
    return grupo;
}

QWidget* VentanaPrincipal::crearIndicadores() {
    auto* grupo = new QWidget;
    auto* linea = new QHBoxLayout(grupo);
    linea->setContentsMargins(0, 0, 0, 0);
    linea->setSpacing(10);
    const auto indicador = [&](const QString& titulo, QLabel*& valor) {
        auto* tarjeta = panel();
        auto* columna = new QVBoxLayout(tarjeta);
        columna->setContentsMargins(12, 7, 12, 7);
        columna->setSpacing(0);
        columna->addWidget(etiqueta(titulo));
        valor = etiqueta("—", "valor");
        columna->addWidget(valor);
        linea->addWidget(tarjeta, 1);
    };
    indicador("TIEMPO SIMULADO", reloj_);
    indicador("EMERGENCIAS ACTIVAS", activas_);
    indicador("UNIDADES DISPONIBLES", unidades_);
    indicador("COMBUSTIBLE LIBRE", combustible_);
    return grupo;
}

QWidget* VentanaPrincipal::crearOperaciones() {
    auto* principal = new QSplitter(Qt::Horizontal);
    principal->setChildrenCollapsible(false);
    auto* izquierda = new QSplitter(Qt::Vertical);
    izquierda->setChildrenCollapsible(false);

    auto* mapaPanel = panel();
    auto* mapaColumna = new QVBoxLayout(mapaPanel);
    mapaColumna->setContentsMargins(10, 9, 10, 8);
    mapaColumna->setSpacing(7);
    auto* mapaCabecera = new QHBoxLayout;
    mapaCabecera->addWidget(etiqueta("Mapa táctico", "titulo"));
    mapaCabecera->addStretch();
    vientoTexto_ = etiqueta("Viento");
    mapaCabecera->addWidget(vientoTexto_);
    viento_ = new QSlider(Qt::Horizontal);
    viento_->setObjectName("viento");
    viento_->setAccessibleName("Velocidad del viento en km/h");
    viento_->setRange(0, 65);
    viento_->setFixedWidth(89);
    viento_->setTracking(false);
    mapaCabecera->addWidget(viento_);
    mapaColumna->addLayout(mapaCabecera);
    mapa_ = new MapaTactico(vista_, seleccionado_, [this](int id) { seleccionarIncidente(id); });
    mapa_->setObjectName("mapa");
    mapaColumna->addWidget(mapa_, 1);
    auto* leyenda = new QHBoxLayout;
    leyenda->addWidget(etiqueta("Mapa esquemático · unidades cartesianas"));
    leyenda->addStretch();
    leyenda->addWidget(etiqueta("● Alerta   ▲ Forestal   ◆ Epicentro   ▪ Unidad"));
    mapaColumna->addLayout(leyenda);
    izquierda->addWidget(mapaPanel);

    auto* telemetria = panel();
    auto* telemetriaColumna = new QVBoxLayout(telemetria);
    telemetriaColumna->setContentsMargins(10, 7, 10, 8);
    telemetriaColumna->setSpacing(5);
    auto* telemetriaCabecera = new QHBoxLayout;
    telemetriaCabecera->addWidget(etiqueta("Telemetría", "titulo"));
    telemetriaCabecera->addStretch();
    auto* reporte = boton("Exportar reporte", "exportar");
    telemetriaCabecera->addWidget(reporte);
    telemetriaColumna->addLayout(telemetriaCabecera);
    consola_ = new QPlainTextEdit;
    consola_->setObjectName("telemetria");
    consola_->setAccessibleName("Telemetría de operaciones");
    consola_->setReadOnly(true);
    consola_->setMaximumBlockCount(150);
    consola_->setMinimumHeight(57);
    consola_->setLineWrapMode(QPlainTextEdit::NoWrap);
    telemetriaColumna->addWidget(consola_);
    izquierda->addWidget(telemetria);
    izquierda->setStretchFactor(0, 4);
    izquierda->setStretchFactor(1, 1);
    izquierda->setSizes({430, 140});
    principal->addWidget(izquierda);

    auto* operaciones = panel();
    operaciones->setMinimumWidth(346);
    auto* columna = new QVBoxLayout(operaciones);
    columna->setContentsMargins(10, 9, 10, 9);
    columna->setSpacing(7);
    columna->addWidget(etiqueta("Alertas priorizadas", "titulo"));
    columna->addWidget(etiqueta("Distancias a unidades disponibles · u."));
    alertas_ = new QListWidget;
    alertas_->setObjectName("alertas");
    alertas_->setAccessibleName("Alertas ordenadas por prioridad");
    alertas_->setItemDelegate(new TarjetaAlerta(alertas_));
    alertas_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    alertas_->setMinimumHeight(115);
    columna->addWidget(alertas_, 1);

    opciones_ = new QTabWidget;
    opciones_->setObjectName("opciones");
    opciones_->addTab(crearBuilder(), "Builder · Brigadas");
    opciones_->addTab(crearPrototipos(), "Prototype · Flota");
    columna->addWidget(opciones_);

    principal->addWidget(operaciones);
    principal->setStretchFactor(0, 3);
    principal->setStretchFactor(1, 0);
    principal->setSizes({880, 365});

    connect(alertas_, &QListWidget::currentItemChanged, this, [this](const QListWidgetItem* actual) {
        if (actual) seleccionarIncidente(actual->data(IdAlerta).toInt());
    });
    connect(viento_, &QSlider::valueChanged, this, [this](int kmh) {
        central_.ajustarViento(kmh);
        refrescar();
    });
    connect(reporte, &QPushButton::clicked, this, &VentanaPrincipal::exportar);
    return principal;
}

QWidget* VentanaPrincipal::crearBuilder() {
    auto* widget = new QWidget;
    auto* columna = new QVBoxLayout(widget);
    columna->setContentsMargins(8, 7, 8, 8);
    columna->setSpacing(5);
    objetivo_ = etiqueta("Selecciona una alerta pendiente.");
    objetivo_->setWordWrap(true);
    columna->addWidget(objetivo_);

    auto* campos = new QHBoxLayout;
    perfil_ = new QComboBox;
    perfil_->setObjectName("perfil");
    perfil_->setAccessibleName("Perfil de brigada");
    for (auto perfil : {Perfil::USAR, Perfil::Forestal, Perfil::Urbana, Perfil::Medica, Perfil::Personalizada})
        perfil_->addItem(q(DirectorDespacho::nombrePerfil(perfil)), static_cast<int>(perfil));
    metrica_ = new QComboBox;
    metrica_->setObjectName("metrica");
    metrica_->setAccessibleName("Métrica de proximidad");
    metrica_->addItem("Manhattan", static_cast<int>(Metrica::Manhattan));
    metrica_->addItem("Euclidiana", static_cast<int>(Metrica::Euclidiana));
    campos->addWidget(perfil_, 1);
    campos->addWidget(metrica_);
    columna->addLayout(campos);

    componentes_ = etiqueta(QString());
    componentes_->setWordWrap(true);
    columna->addWidget(componentes_);

    personalizar_ = new QWidget;
    auto* componentes = new QGridLayout(personalizar_);
    componentes->setContentsMargins(0, 0, 0, 0);
    componentes->setSpacing(3);
    const std::array<const char*, 9> etiquetas{"Patrulla", "UCI", "Forestal", "USAR", "Cisterna", "Dron", "K9", "Máquina", "SERFOR"};
    for (std::size_t i = 0; i < etiquetas.size(); ++i) {
        auto* campo = new QSpinBox;
        campo->setRange(0, 4);
        campo->setPrefix(QString::fromUtf8(etiquetas.at(i)) + ' ');
        campo->setAccessibleName(q(nombre(static_cast<TipoUnidad>(i))));
        campo->setToolTip(q(nombre(static_cast<TipoUnidad>(i))));
        campo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        campo->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        componentes->addWidget(campo, i / 3, i % 3);
        cantidades_.push_back(campo);
    }
    columna->addWidget(personalizar_);
    personalizar_->hide();

    despacho_ = boton("Despachar brigada", "primario");
    automatico_ = boton("Despacho automático", "automatico");
    automatico_->setToolTip("Usa el perfil recomendado de la emergencia pendiente con mayor prioridad.");
    auto* botones = new QHBoxLayout;
    botones->addWidget(despacho_, 1);
    botones->addWidget(automatico_, 1);
    columna->addLayout(botones);
    contexto_ = etiqueta(QString());
    contexto_->setWordWrap(true);
    columna->addWidget(contexto_);

    connect(perfil_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { actualizarBuilder(); });
    connect(despacho_, &QPushButton::clicked, this, [this] {
        const auto perfil = static_cast<Perfil>(perfil_->currentData().toInt());
        const auto metrica = static_cast<Metrica>(metrica_->currentData().toInt());
        SolicitudDespacho solicitud{seleccionado_, perfil, metrica, {}};
        for (std::size_t i = 0; i < cantidades_.size(); ++i) {
            solicitud.componentes.insert(solicitud.componentes.end(), cantidades_.at(i)->value(), static_cast<TipoUnidad>(i));
        }
        notificar(q(motor_.despachar(solicitud).mensaje));
        refrescar();
    });
    connect(automatico_, &QPushButton::clicked, this, [this] {
        const auto primero = std::find_if(vista_.incidentes.begin(), vista_.incidentes.end(), [](const auto& alerta) {
            return alerta.estado == EstadoIncidente::Pendiente;
        });
        if (primero == vista_.incidentes.end()) return;
        seleccionarIncidente(primero->id);
        const auto metrica = static_cast<Metrica>(metrica_->currentData().toInt());
        notificar(q(motor_.despachar({primero->id, perfilRecomendado(*primero), metrica, {}}).mensaje));
        refrescar();
    });
    return widget;
}

QWidget* VentanaPrincipal::crearPrototipos() {
    auto* widget = new QWidget;
    auto* columna = new QVBoxLayout(widget);
    columna->setContentsMargins(8, 7, 8, 8);
    auto* campos = new QHBoxLayout;
    tipoClon_ = new QComboBox;
    tipoClon_->setObjectName("tipoClon");
    tipoClon_->setAccessibleName("Prototipo de unidad");
    for (int i = 0; i < 9; ++i) tipoClon_->addItem(q(nombre(static_cast<TipoUnidad>(i))), i);
    baseClon_ = new QComboBox;
    baseClon_->setObjectName("baseClon");
    baseClon_->setAccessibleName("Base del clon");
    for (const auto& distrito : distritos()) baseClon_->addItem(q(distrito.nombre));
    campos->addWidget(tipoClon_, 1);
    campos->addWidget(baseClon_, 1);
    columna->addLayout(campos);
    auto* clonar = boton("Clonar unidad", "clonar");
    columna->addWidget(clonar);
    flota_ = new QListWidget;
    flota_->setObjectName("flota");
    flota_->setAccessibleName("Estado de la flota");
    flota_->setMinimumHeight(62);
    flota_->setMaximumHeight(93);
    columna->addWidget(flota_);
    connect(clonar, &QPushButton::clicked, this, [this] {
        const auto tipo = static_cast<TipoUnidad>(tipoClon_->currentData().toInt());
        const int id = central_.clonar(tipo, baseClon_->currentIndex());
        notificar(QString("U-%1 incorporada · %2 · %3").arg(id).arg(q(nombre(tipo)), baseClon_->currentText()));
        refrescar();
        flota_->scrollToBottom();
    });
    return widget;
}

void VentanaPrincipal::refrescar() {
    vista_ = central_.instantanea();
    const int tiempo = static_cast<int>(vista_.segundos);
    reloj_->setText(QString("%1:%2").arg(tiempo / 60, 2, 10, QChar('0')).arg(tiempo % 60, 2, 10, QChar('0')));
    iniciar_->setText(motor_.pausado() ? (tiempo ? "Reanudar" : "Iniciar simulación") : "Pausar");
    const auto activas = std::count_if(vista_.incidentes.begin(), vista_.incidentes.end(), [](const auto& alerta) {
        return alerta.estado != EstadoIncidente::Resuelto;
    });
    const auto disponibles = std::count_if(vista_.unidades.begin(), vista_.unidades.end(), [](const auto& unidad) {
        return unidad.estado == EstadoUnidad::Disponible;
    });
    activas_->setText(QString::number(activas));
    unidades_->setText(QString("%1 / %2").arg(disponibles).arg(vista_.unidades.size()));
    combustible_->setText(QString("%1 L").arg(vista_.combustibleLibre, 0, 'f', 1));
    combustible_->setToolTip(QString("Reservado: %1 L · Consumido: %2 L")
        .arg(vista_.combustibleReservado, 0, 'f', 1).arg(vista_.combustibleConsumido, 0, 'f', 1));
    const int kmh = static_cast<int>(vista_.condiciones.clima.viento);
    vientoTexto_->setText(QString("Viento %1 km/h").arg(kmh));
    if (!viento_->isSliderDown()) {
        const QSignalBlocker bloqueo(viento_);
        viento_->setValue(kmh);
    }

    std::vector<const VistaIncidente*> orden;
    for (const auto& alerta : vista_.incidentes) {
        if (alerta.estado != EstadoIncidente::Resuelto || alerta.tipo == TipoIncidente::Sismo) orden.push_back(&alerta);
    }
    bool mantener = alertas_->count() == static_cast<int>(orden.size());
    if (mantener) {
        for (std::size_t i = 0; i < orden.size(); ++i) {
            if (alertas_->item(static_cast<int>(i))->data(IdAlerta).toInt() != orden[i]->id) {
                mantener = false;
                break;
            }
        }
    }
    const QSignalBlocker bloqueo(alertas_);
    const int barra = alertas_->verticalScrollBar()->value();
    if (!mantener) alertas_->clear();
    bool seleccionValida = false;
    int fila = 0;
    for (const auto* alerta : orden) {
        auto* item = mantener ? alertas_->item(fila) : new QListWidgetItem(alertas_);
        item->setText(QString("INC-%1  %2").arg(alerta->id).arg(q(alerta->datos.detalle)));
        item->setData(IdAlerta, alerta->id);
        item->setData(SeveridadAlerta, alerta->datos.severidad);
        item->setData(CabeceraAlerta, QString("%1 · P %2 · %3")
            .arg(q(distritos().at(alerta->datos.distrito).nombre))
            .arg(alerta->prioridad, 0, 'f', 2)
            .arg(alerta->tipo == TipoIncidente::Sismo ? "Epicentro" : q(nombre(alerta->estado))));
        QString detalle;
        if (alerta->tipo == TipoIncidente::Sismo) {
            detalle = "Evento detonante";
        } else if (alerta->estado == EstadoIncidente::Pendiente) {
            detalle = QString("Eucl. %1 · Manh. %2").arg(valorDistancia(alerta->euclidiana), valorDistancia(alerta->manhattan));
        } else if (alerta->estado == EstadoIncidente::EnRuta) {
            detalle = "Brigada en desplazamiento";
        } else {
            detalle = QString("Atención %1 %").arg(static_cast<int>(alerta->progreso * 100));
        }
        if (alerta->hectareas > 0) detalle += QString(" · %1 ha").arg(alerta->hectareas, 0, 'f', 1);
        if (alerta->datos.origen) detalle += QString(" · origen #%1").arg(alerta->datos.origen);
        item->setData(DistanciaAlerta, detalle);
        item->setToolTip(item->text() + '\n' + item->data(CabeceraAlerta).toString() + '\n' + detalle);
        if (alerta->id == seleccionado_) {
            if (alertas_->currentItem() != item) alertas_->setCurrentItem(item);
            seleccionValida = true;
        }
        ++fila;
    }
    if (!mantener) alertas_->verticalScrollBar()->setValue(barra);
    if (!seleccionValida) {
        const auto siguiente = std::find_if(orden.begin(), orden.end(), [](const auto* item) {
            return item->estado == EstadoIncidente::Pendiente;
        });
        if (siguiente != orden.end()) seleccionarIncidente((*siguiente)->id);
        else seleccionado_ = 0;
    }

    while (flota_->count() > static_cast<int>(vista_.unidades.size())) delete flota_->takeItem(flota_->count() - 1);
    int indice = 0;
    for (const auto& unidad : vista_.unidades) {
        auto* item = indice < flota_->count() ? flota_->item(indice) : new QListWidgetItem(flota_);
        item->setText(QString("U-%1 · %2 · %3").arg(unidad.id).arg(q(nombre(unidad.tipo)), q(nombre(unidad.estado))));
        item->setToolTip(q(distritos().at(unidad.distritoBase).nombre));
        ++indice;
    }

    const auto inicio = vista_.totalRegistros - vista_.telemetria.size();
    if (logsMostrados_ < inicio || logsMostrados_ > vista_.totalRegistros) {
        consola_->clear();
        logsMostrados_ = inicio;
    }
    for (auto i = logsMostrados_; i < vista_.totalRegistros; ++i)
        consola_->appendPlainText(q(vista_.telemetria.at(i - inicio)));
    logsMostrados_ = vista_.totalRegistros;

    actualizarBuilder();
    mapa_->update();
}

void VentanaPrincipal::seleccionarIncidente(int id) {
    seleccionado_ = id;
    const QSignalBlocker bloqueo(alertas_);
    for (int i = 0; i < alertas_->count(); ++i) {
        if (alertas_->item(i)->data(IdAlerta).toInt() == id) {
            alertas_->setCurrentRow(i);
            alertas_->scrollToItem(alertas_->item(i));
            break;
        }
    }
    const auto encontrado = std::find_if(vista_.incidentes.begin(), vista_.incidentes.end(), [id](const auto& alerta) {
        return alerta.id == id;
    });
    if (encontrado != vista_.incidentes.end()) {
        perfil_->setCurrentIndex(perfil_->findData(static_cast<int>(perfilRecomendado(*encontrado))));
    }
    actualizarBuilder();
    mapa_->update();
}

void VentanaPrincipal::actualizarBuilder() {
    const auto perfil = static_cast<Perfil>(perfil_->currentData().toInt());
    const bool personalizado = perfil == Perfil::Personalizada;
    personalizar_->setVisible(personalizado);
    componentes_->setVisible(!personalizado);
    if (!personalizado) {
        QStringList lista;
        for (const auto tipo : DirectorDespacho::requisitos(perfil)) lista << q(nombre(tipo));
        componentes_->setText(lista.join(" · "));
    }

    const auto actual = std::find_if(vista_.incidentes.begin(), vista_.incidentes.end(), [this](const auto& alerta) {
        return alerta.id == seleccionado_;
    });
    const bool disponible = actual != vista_.incidentes.end() && actual->estado == EstadoIncidente::Pendiente;
    objetivo_->setText(actual == vista_.incidentes.end() ? "Sin alerta seleccionada"
        : QString("Objetivo INC-%1 · %2").arg(actual->id).arg(q(distritos().at(actual->datos.distrito).nombre)));
    despacho_->setEnabled(disponible);
    automatico_->setEnabled(std::any_of(vista_.incidentes.begin(), vista_.incidentes.end(), [](const auto& alerta) {
        return alerta.estado == EstadoIncidente::Pendiente;
    }));
    const auto brigada = std::find_if(vista_.brigadas.begin(), vista_.brigadas.end(), [this](const auto& item) {
        return item.incidente == seleccionado_;
    });
    contexto_->setVisible(brigada != vista_.brigadas.end());
    if (brigada != vista_.brigadas.end()) {
        contexto_->setText(QString("%1 personas · %2 L de agua · %3 de capacidad")
            .arg(brigada->recursos.personal).arg(brigada->recursos.agua).arg(brigada->recursos.capacidad));
    }
}

void VentanaPrincipal::notificar(const QString& mensaje) { mensaje_->setText(mensaje); }

void VentanaPrincipal::exportar() {
    const auto archivo = QFileDialog::getSaveFileName(this, "Exportar reporte de operaciones",
        QDir::home().filePath("Reporte_Arequipa105.txt"), "Texto UTF-8 (*.txt)");
    if (archivo.isEmpty()) return;
    const QFileInfo destino(archivo);
    const QString temporal = destino.absoluteDir().filePath(
        QStringLiteral(".arequipa105-") + QUuid::createUuid().toString(QUuid::WithoutBraces));
    QFile salida(temporal);
    if (!salida.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        QMessageBox::warning(this, "Error de exportación", salida.errorString());
        return;
    }

    const auto contenido = QByteArray::fromStdString(central_.reporte());
    const bool escrito = salida.write(contenido) == contenido.size() && salida.flush();
    salida.close();
    QString error;
    if (!escrito || salida.error() != QFileDevice::NoError) {
        error = salida.errorString();
    } else {
        const auto rutaNativa = [](const QString& ruta) -> std::filesystem::path {
#ifdef Q_OS_WIN
            return ruta.toStdWString();
#else
            return QFile::encodeName(ruta).toStdString();
#endif
        };
        std::error_code fallo;
        std::filesystem::rename(rutaNativa(temporal), rutaNativa(destino.absoluteFilePath()), fallo);
        if (fallo) error = QString::fromLocal8Bit(fallo.message().c_str());
    }
    if (!error.isEmpty()) {
        QFile::remove(temporal);
        QMessageBox::warning(this, "Error de exportación", error);
        return;
    }
    notificar("Reporte guardado · " + QDir::toNativeSeparators(archivo));
}

void VentanaPrincipal::reiniciar() {
    const auto respuesta = QMessageBox::question(this, "Nuevo turno",
        "¿Reiniciar tiempo, flota, emergencias y telemetría del turno actual?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (respuesta != QMessageBox::Yes) return;
    seleccionado_ = 0;
    logsMostrados_ = 0;
    consola_->clear();
    for (auto* cantidad : cantidades_) cantidad->setValue(0);
    opciones_->setCurrentIndex(0);
    motor_.reiniciar(static_cast<Escenario>(escenarios_->currentIndex()));
    refrescar();
    notificar("Nuevo turno listo. Inicia la simulación para mover las unidades.");
}
