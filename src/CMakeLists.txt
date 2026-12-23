set(valenz_SRCS
    main.cpp
    controllers/inputmethodsclient.cpp
    controllers/inputmethodsclient.h
    controllers/valenzbridge.cpp
    controllers/valenzbridge_properties.cpp
    controllers/valenzbridge_controlcenter.cpp
    controllers/valenzbridge_controlcenter_runtime.cpp
    controllers/valenzbridge_workspace.cpp
    controllers/valenzbridge_mpris.cpp
    controllers/valenzbridge_artwork.cpp
    controllers/valenzbridge_weather.cpp
    controllers/valenzbridge_config.cpp
    controllers/valenzbridge_systray.cpp
    controllers/valenzbridge_notifications.cpp)

qt_add_executable(${PROJECT_NAME}
    MANUAL_FINALIZATION
    ${valenz_SRCS})

set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

target_compile_definitions(${PROJECT_NAME} PRIVATE
    VALENZ_GPU_POWER_LEASE_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/valenz-gpu-power-lease")

if(CMAKE_CONFIGURATION_TYPES)
    foreach(_cfg ${CMAKE_CONFIGURATION_TYPES})
        string(TOUPPER "${_cfg}" _cfg_upper)
        set_target_properties(${PROJECT_NAME} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY_${_cfg_upper} "${CMAKE_BINARY_DIR}/bin")
    endforeach()
endif()

qt_add_qml_module(${PROJECT_NAME}
    URI app.valenz
    VERSION 1.0
    NO_PLUGIN
    NO_IMPORT_SCAN
    RESOURCE_PREFIX /
    QML_FILES
    main.qml
    modules/ControlCenter.qml
    modules/WorkspaceBadge.qml
    modules/WorkspaceNavigation.qml
    modules/MprisControl.qml
    modules/MprisSourcesPopup.qml
    modules/PanelPopup.qml
    modules/WorkspaceMovePopup.qml
    modules/WindowTitle.qml
    modules/WeatherClock.qml
    modules/CalendarPopup.qml
    modules/SystemTray.qml
    modules/ScreenCapturePopup.qml
    modules/ScreenCaptureButton.qml
    modules/InputMethodsButton.qml
    modules/VicinaeButton.qml
    modules/ControlCenterButton.qml
    modules/NotificationsCenter.qml
    modules/NotificationsCenterButton.qml
    modules/NotificationsBubble.qml
    RESOURCES
    assets/cover_32x32.svg
    assets/cover_64x64.svg)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
    MauiKit4
    MauiKit4::Calendar
    MauiKitSystem::Control
    KF6::BluezQt
    KF6::ConfigCore
    KF6::ColorScheme
    KF6::I18n
    KF6::I18nQml
    ICU::i18n
    ICU::uc
    LayerShellQt::Interface
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

add_executable(valenz-gpu-power-lease helpers/gpu_power_lease.cpp)
install(TARGETS valenz-gpu-power-lease RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})

qt_finalize_target(${PROJECT_NAME})

target_precompile_headers(${PROJECT_NAME} PRIVATE
    <QDebug>
    <QFileInfo>
    <QGuiApplication>
    <QQmlEngine>
    <QQuickWindow>
)
