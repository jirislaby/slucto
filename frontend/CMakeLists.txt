set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(QT_COMPONENTS Core Gui PrintSupport Sql Widgets)
find_package(Qt6 6.4 REQUIRED COMPONENTS ${QT_COMPONENTS} LinguistTools)

add_compile_definitions(QT_NO_FOREACH QT_DEPRECATED_WARNINGS)

add_executable(slucto
	database.cpp
	database.h
	faktura.html
	invoiceprinter.cpp
	invoiceprinter.h
	invoicelist.cpp
	invoicelist.h
	itemmodel.cpp
	itemmodel.h
	main.cpp
	mainwindow.cpp
	mainwindow.h
	mainwindow.ui
	newinvoice.cpp
	newinvoice.h
	newinvoice.ui
	resources.qrc
)

add_compile_definitions(QT_DEPRECATED_WARNINGS)

target_link_libraries(slucto Qt::Core Qt::Gui Qt::PrintSupport Qt::Sql Qt::Widgets)

# translations are installed separately as
# ${CMAKE_INSTALL_DATADIR}/slucto/translations/slucto_<lang>.qm
set(SLUCTO_TRANSLATIONS_DIR ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/translations)
target_compile_definitions(slucto PRIVATE
	SLUCTO_TRANSLATIONS_DIR="${CMAKE_INSTALL_FULL_DATADIR}/${PROJECT_NAME}/translations"
)

# also provides the update_translations target (runs lupdate)
qt_add_translations(slucto
	TS_FILES ${PROJECT_SOURCE_DIR}/trans/slucto_cs.ts
	LUPDATE_OPTIONS -no-obsolete -locations relative
	QM_FILES_OUTPUT_VARIABLE QM_FILES
)

install(FILES ${QM_FILES}
	DESTINATION ${SLUCTO_TRANSLATIONS_DIR}
)

install(TARGETS slucto
	RUNTIME
)

install(FILES slucto.desktop
	DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
