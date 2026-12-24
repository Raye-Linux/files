
# movetonewfolderitemaction plugin

kcoreaddons_add_plugin(movetonewfolderitemaction
    SOURCES movetonewfolderitemaction.cpp movetonewfolderitemaction.h
    INSTALL_NAMESPACE "kf6/kfileitemaction")

target_link_libraries(movetonewfolderitemaction
    KF6::I18n
    KF6::KIOCore
    KF6::KIOWidgets
    KF6::KIOFileWidgets)

#hidefileitemaction plugin
kcoreaddons_add_plugin(hidefileitemaction
    SOURCES hidefileitemaction.cpp hidefileitemaction.h
    INSTALL_NAMESPACE "kf6/kfileitemaction")

target_link_libraries(hidefileitemaction
    KF6::CoreAddons
    KF6::I18n
    KF6::KIOCore
    KF6::KIOWidgets)

if(NOT WIN32)
    # setfoldericon plugin

    kcoreaddons_add_plugin(setfoldericonitemaction
        SOURCES setfoldericonitemaction.cpp setfoldericonitemaction.h ../dolphindebug.h ../dolphindebug.cpp
                ../raye/menu/foldercolor.cpp ../raye/menu/foldercolor.h
        INSTALL_NAMESPACE "kf6/kfileitemaction")

    # Raye: the Folder color menu of Files, with its words. Built in, so that
    # the desktop does not load the whole of Files for one menu.
    set_source_files_properties(../raye/menu/foldercolor.cpp PROPERTIES
        COMPILE_OPTIONS "-UTRANSLATION_DOMAIN;-DTRANSLATION_DOMAIN=\"raye-files\"")
    target_include_directories(setfoldericonitemaction PRIVATE ${CMAKE_BINARY_DIR}/src)

    target_link_libraries(setfoldericonitemaction
        KF6::ConfigCore
        KF6::IconThemes
        KF6::WidgetsAddons
        KF6::I18n
        KF6::KIOCore
        KF6::KIOWidgets)
endif()

