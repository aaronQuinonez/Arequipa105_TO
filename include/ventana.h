#pragma once

#include "motor.h"

#include <QMainWindow>
#include <atomic>

class QLabel;
class QComboBox;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QTabWidget;
class MapaTactico;

class VentanaPrincipal final : public QMainWindow {
public:
    VentanaPrincipal();
    ~VentanaPrincipal() override;

private:
    QWidget* crearCabecera();
    QWidget* crearIndicadores();
    QWidget* crearOperaciones();
    QWidget* crearBuilder();
    QWidget* crearPrototipos();
    void refrescar();
    void seleccionarIncidente(int id);
    void actualizarBuilder();
    void notificar(const QString& mensaje);
    void exportar();
    void reiniciar();

    CentralComando105& central_;
    std::atomic<bool> refrescoPendiente_{false};
    MotorSimulacion motor_;
    VistaCentral vista_{};
    MapaTactico* mapa_ = nullptr;
    QComboBox* escenarios_ = nullptr;
    QComboBox* perfil_ = nullptr;
    QComboBox* metrica_ = nullptr;
    QComboBox* tipoClon_ = nullptr;
    QComboBox* baseClon_ = nullptr;
    QSlider* viento_ = nullptr;
    QListWidget* alertas_ = nullptr;
    QListWidget* flota_ = nullptr;
    QPlainTextEdit* consola_ = nullptr;
    QLabel* contexto_ = nullptr;
    QLabel* componentes_ = nullptr;
    QLabel* reloj_ = nullptr;
    QLabel* activas_ = nullptr;
    QLabel* unidades_ = nullptr;
    QLabel* combustible_ = nullptr;
    QLabel* vientoTexto_ = nullptr;
    QLabel* mensaje_ = nullptr;
    QLabel* objetivo_ = nullptr;
    QPushButton* iniciar_ = nullptr;
    QPushButton* despacho_ = nullptr;
    QPushButton* automatico_ = nullptr;
    QTabWidget* opciones_ = nullptr;
    QWidget* personalizar_ = nullptr;
    std::vector<QSpinBox*> cantidades_;
    std::size_t logsMostrados_ = 0;
    int seleccionado_ = 0;
};
