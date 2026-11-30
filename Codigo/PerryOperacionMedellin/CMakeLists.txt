cmake_minimum_required(VERSION 3.19)
project(PerryOperacionMedellin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Multimedia)

qt_standard_project_setup()

qt_add_executable(PerryOperacionMedellin
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.h mainwindow.cpp
    personaje.h personaje.cpp
    jugador.h jugador.cpp
    villano.h villano.cpp
    sprite.h sprite.cpp
    llave.h llave.cpp
    vehiculo.h vehiculo.cpp
    liana.h liana.cpp
    objeto.h objeto.cpp
    proyectil.h proyectil.cpp
    mainwindow.ui
    configuracion.h configuracioncarretera.h configuracionhacienda.h
    dificultad.h eventossonido.h memoriacombate.h
)

target_link_libraries(PerryOperacionMedellin
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Multimedia
)

include(GNUInstallDirs)

install(TARGETS PerryOperacionMedellin
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET PerryOperacionMedellin
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

qt_add_resources(PerryOperacionMedellin "imagenes_juego"
    PREFIX "/"
    FILES
        imagenes/perry.png
        imagenes/hipopotamos.png
        imagenes/policias.png
        imagenes/carro_perry.png
        imagenes/carro_policia.png
        imagenes/bala.png
        imagenes/barrera.png
        imagenes/lodo.png
        imagenes/pisos_casa.png
        imagenes/muebles_casa.png
        imagenes/liana.png
        imagenes/agua_hacienda.png
        imagenes/suelo_hacienda.png
        imagenes/asfalto_carretera.png
        imagenes/llano_carretera.png
        imagenes/intro_laboratorio.png
        imagenes/intro_hacienda.png
        imagenes/intro_doof.png
        imagenes/intro_doof_accion.png
        sonidos/intro_original.wav
        imagenes/casas_edificios.png
        imagenes/panorama_hacienda.png
        imagenes/entrada_hacienda.png
        imagenes/popeye.png
        imagenes/interior_hacienda.png
        imagenes/escobar.png
        sonidos/perry.mp3
        sonidos/popeye.mp3
        sonidos/victoria_popeye.mp3
        sonidos/accion.wav
        sonidos/alarma.wav
        sonidos/camuflaje.wav
        sonidos/derrota.wav
        sonidos/disparo.wav
        sonidos/escudo.wav
        sonidos/impacto.wav
        sonidos/llave.wav
        sonidos/salto.wav
        sonidos/sigilo.wav
        sonidos/victoria.wav
)

