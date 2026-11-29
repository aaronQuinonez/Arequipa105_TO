# Sistema Táctico de Despacho y Simulación Concurrente de Emergencias Urbanas ("Arequipa 105")

**Informe Técnico de Arquitectura de Software, Patrones Creacionales y Concurrencia C++ / Qt**

## 1. Resumen Ejecutivo

El presente informe técnico describe la arquitectura, diseño funcional y especificación formal del **Sistema Táctico de Despacho "Arequipa 105"**. La aplicación aborda la problemática del despacho de unidades de socorro y la gestión interactiva de incidentes urbanos y desastres naturales de alta complejidad (incendios forestales en áreas periurbanas, actividad sísmica y colapsos estructurales, colisiones de tránsito masivas y emergencias médicas) dentro de la provincia de Arequipa. El sistema integra el paradigma de la Programación Orientada a Objetos Moderna en C++20, ejecutando hilos paralelos de cálculo táctico y sincronización de memoria mediante mutexes, combinados con una interfaz gráfica reactiva basada en Qt Widgets.

## 2. Planteamiento del Problema y Justificación

En escenarios de desastres naturales o situaciones de crisis urbana —como los recientes incendios forestales en las faldas del volcán Chachani y Misti o la constante actividad sísmica en la región Arequipa—, la respuesta rápida de los servicios de emergencia (Policía Nacional, Cuerpo General de Bomberos, SAMU y brigadas de rescate) se ve obstaculizada por la falta de unificación en la toma de decisiones, la asignación ineficiente de unidades heterogéneas y los bloqueos en tiempo real sobre recursos compartidos. Los sistemas de despacho convencionales sufren de cuellos de botella cuando ocurren eventos telúricos que desencadenan múltiples emergencias secundarias en cascada de manera simultánea.

El proyecto justifica su desarrollo como una plataforma informática de alto rendimiento en C++ capaz de procesar múltiples hilos de ejecución simultáneos (simulando desplazamientos de patrullas, velocidad de propagación de incendios y atención de rescates) sin congelar la experiencia visual del operador. Mediante la aplicación rigurosa de patrones creacionales, el sistema garantiza un código modular, extensible y de fácil mantenimiento.

## 3. Objetivos del Sistema

### 3.1. Objetivo General

Diseñar e implementar una plataforma de software concurrente en C++ y Qt Widgets que simule la central de comando 105 de Arequipa, automatizando la recepción, priorización, conformación modular de brigadas interinstitucionales y asignación óptima por proximidad geográfica ante emergencias urbanas y desastres naturales en tiempo real.

### 3.2. Objetivos Específicos

* Implementar los patrones de diseño creacionales **Singleton**, **Factory Method**, **Builder**, **Prototype** y **Abstract Factory** para la construcción robusta de entidades del dominio.

* Modelar casuísticas complejas como incendios forestales dinámicos y sismos masivos que generan incidentes concurrentes en cascada.

* Garantizar el procesamiento concurrente sin condiciones de carrera mediante el uso de `std::thread`, `std::mutex` y `std::lock_guard` en la simulación de desplazamiento y atención de incidentes.

* Desarrollar componentes genéricos (`templates`) para la gestión priorizada de eventos y la sobrecarga de operadores para el cálculo aritmético de severidad y presupuestos operativos.

* Construir una interfaz de usuario fluida con Qt Widgets, vinculando los eventos concurrentes del núcleo C++ mediante la arquitectura de *Signals & Slots*.

## 4. Alcance y Requerimientos Funcionales

El sistema contempla la representación de la ciudad dividida en distritos clave (Centro Histórico, Yanahuara, Cerro Colorado, Paucarpata, Cayma, Alto Selva Alegre, Chiguata, Bustamante y Rivero, entre otros), cada uno configurado con métricas de vulnerabilidad, tráfico y coordenadas cartesianas.

| Módulo | Funcionalidad Principal | Mecanismo Técnico | 
| ----- | ----- | ----- | 
| **Recepción y Clasificación de Emergencias** | Generación dinámica de incidentes urbanos, incendios forestales con tasa de propagación y eventos sísmicos con magnitud/réplicas en cascada. | `IncidenteFactory` (Factory Method) + Cola de Prioridad Template. | 
| **Conformación de Brigadas Especializadas** | Ensamble a medida de equipos multidisciplinarios (ej. Brigada Forestal: Bomberos + SERFOR + Cisterna + Dron Térmico; Brigada USAR: Rescatistas + Caninos + Maquinaria + Ambulancia). | `BrigadaBuilder` (Builder Pattern) con perfiles predeterminados por el Director. | 
| **Despacho Automatizado** | Cálculo instantáneo de la unidad más cercana en función de la métrica de distancia geográfica seleccionada. | Algoritmos de Distancia Manhattan y Euclidiana con iteradores genéricos. | 
| **Simulación Multihilo** | Ejecución paralela de rutas, consumo de combustible, tiempo de atenuación del incidente y retorno a base. | Hilos `std::thread` independientes por unidad con protección de recursos vía `std::mutex`. | 
| **Gestión Ambiental y Geofísica** | Aplicación de condiciones climáticas y de amenaza sísmica (Temporada de Vientos/Incendios, Enjambre Sísmico, Hora Punta) que alteran velocidades y riesgos. | `EscenarioUrbanoFactory` (Abstract Factory). | 

## 5. Arquitectura de Software y Patrones Creacionales

La arquitectura del sistema sigue una separación en capas (Núcleo de Dominio, Capa Concurrente y Capa de Presentación Qt). Se aplican de forma estricta los cinco patrones creacionales para resolver problemas específicos del dominio:

### 5.1. Singleton (`CentralComando105`)

Garantiza la existencia de una única instancia central que administra el estado global de la ciudad, la lista maestra de unidades activas, el presupuesto operativo de combustible y el registro histórico (*logger*) de eventos. El acceso se realiza mediante un método estático thread-safe con inicialización `std::call_once`.

### 5.2. Factory Method (`IncidenteFactory`)

Define la interfaz para crear objetos de tipo `IncidenteUrbano`, delegando a subclases específicas la instanciación de clases concretas:

* `CreadorIncendioForestal`: Instancia `IncendioForestal`, incorporando parámetros como hectáreas afectadas, dirección del viento y velocidad de propagación.

* `CreadorSismo`: Instancia `SismoTerremoto`, procesando la magnitud Richter, profundidad y la generación programada de eventos secundarios (fugas de gas, derrumbes).

* `CreadorAccidente` y `CreadorEmergenciaMedica`: Instancian eventos urbanos cotidianos.

### 5.3. Builder + Director (`BrigadaBuilder`)

Permite la construcción paso a paso de unidades compuestas complejas. El `DirectorDespacho` coordina la secuencia de ensamblaje para perfiles estandarizados:

* *Brigada USAR (Búsqueda y Rescate Urbano por Sismo):* Rescatistas en estructuras colapsadas + Unidad Canina (K9) + Maquinaria de remoción de escombros + Ambulancia UCI.

* *Fuerza de Tarea Forestal:* Vehículos todoterreno + Guardaparques/SERFOR + Cisterna de gran capacidad + Dron de monitoreo térmico.

### 5.4. Prototype (`CatalogoUnidades`)

Permite duplicar velozmente especímenes de patrullas, ambulancias o unidades de rescate preconfiguradas mediante la función miembro `clone()`. Esto evita el costo de reconfigurar parámetros base (equipamiento, capacidad de agua, instrumental médico) durante picos de emergencias simultáneas provocadas por un desastre sísmico.

### 5.5. Abstract Factory (`EscenarioUrbanoFactory`)

Proporciona una interfaz para crear familias de objetos relacionados (factores de tráfico, severidad de clima y coeficientes de riesgo) sin especificar sus clases concretas:

* `FabricaTemporadaVientos`: Genera condiciones de alta propagación de incendios en zonas periurbanas de Cayma y Alto Selva Alegre.

* `FabricaEnjambreSismico`: Modifica la probabilidad de réplicas sísmicas e incrementa el factor de congestión vial por pánico urbano.

> **Gestión de Memoria Segura (RAII):** Toda la propiedad de objetos dinámicos dentro de las fábricas y contenedores se gestiona mediante punteros inteligentes. Se utiliza `std::unique_ptr` para la transferencia exclusiva de incidentes y `std::shared_ptr` para unidades compartidas entre la lógica de simulación y las vistas de la interfaz gráfica.

## 6. Modelo Matemático y Concurrencia Multihilo

### 6.1. Algoritmos de Despacho y Proximidad Geográfica

El sistema evalúa la asignación de unidades calculando la distancia entre la base/unidad ($P_1$) y el incidente ($P_2$) sobre un plano cartesiano arbitrario abonado a la geografía de Arequipa:

* **Distancia Manhattan (Malla Urbana):**

$$
d_M(P_1, P_2) = \vert{}x_1 - x_2\vert{} + \vert{}y_1 - y_2\vert{}
$$

* **Distancia Euclidiana (Vuelo Dron / Reconocimiento Forestal):**

$$
d_E(P_1, P_2) = \sqrt{(x_1 - x_2)^2 + (y_1 - y_2)^2}
$$

La prioridad de despacho se determina mediante la sobrecarga del operador `operator<` en la clase `Incidente`, ponderando la severidad $S \in [1, 5]$, la vulnerabilidad del distrito $V \in [1, 3]$ y el tiempo transcurrido $t$ en segundos:

$$
\text{Índice de Prioridad} = (S \times 0.5) + (V \times 0.3) + (\log(t + 1) \times 0.2)
$$

### 6.2. Sincronización Concurrente (Threads & Mutex)

Cada unidad de respuesta desplegada ejecuta su ciclo de vida en un hilo dedicado (`std::thread`). En caso de un sismo, donde múltiples emergencias entran simultáneamente a la `ColaPrioridad<T>`, se emplean bloqueos explícitos para evitar condiciones de carrera:

* `std::mutex mtxCentral`: Protege la modificación de variables globales del estado de la ciudad y el inventario de recursos.

* `std::lock_guard<std::mutex>`: Garantiza la liberación del cerrojo bajo el principio RAII al salir del ámbito de la función de actualización de posición.

* `std::atomic<bool>`: Banderas de control ligero para detener limpiamente los hilos al pausar o finalizar la simulación.

## 7. Diseño de la Interfaz Gráfica (Qt 6 Widgets)

La GUI se organiza mediante una ventana principal `QMainWindow` estructurada en paneles independientes:

* **Mapa Táctico de Arequipa:** Representación visual interactiva utilizando un lienzo personalizado de dibujo (`QWidget` con sobrecarga de `paintEvent`) que renderiza posiciones de incidentes (con iconos diferenciados para sismos e incendios forestales) y vehículos en movimiento.

* **Panel Alertas Activas:** Lista en tiempo real de emergencias con códigos de color según severidad, implementado mediante un layout dinámico de tarjetas personalizadas.

* **Consola de Telemetría:** Registro continuo (*log*) que muestra eventos de despacho, llegada y resolución de incidentes, alimentado desde el hilo principal mediante el mecanismo de *Signals & Slots* de Qt.

* **Panel de Control de Emergencias y Clima:** Controles (*combobox*, *sliders*) para cambiar el clima global (Abstract Factory) o simular un sismo masivo de prueba que dispare múltiples hilos concurrentes.

## 8. Especificaciones Técnicas del Entorno

| Componente | Requisito / Herramienta | 
| ----- | ----- | 
| **Estándar de C++** | C++20 (Soporte para `std::concepts`, smart pointers avanzados e hilos dinámicos). | 
| **Framework GUI** | Qt 6.x (Módulos `Qt Widgets`, `Qt Core`, `Qt GUI`). | 
| **Sistema de Compilación** | CMake 3.16+ / QMake. | 
| **Entorno de Desarrollo** | Qt Creator 12+ / Visual Studio 2022 con plugin Qt / CLion. | 
