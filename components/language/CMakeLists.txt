# language is every word FolloUp shows and the one setting that says in which language (APP_ARCHITECTURE §13):
# strings.json is the single table, which generate.py turns, at build time, into the static pack LVGL's translation
# module takes and a constant a key (language/strings.h); web/portal's build makes the setup page's words from the same
# table. Shared: the widgets, the features and the services that answer in the chosen language require it.
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${generated}")  # idf_component_register refuses an include folder that is not there
idf_component_register(SRCS "language.cpp" "text.cpp" "format.cpp" "${generated}/strings.cpp"
                       INCLUDE_DIRS "include" "${generated}"
                       PRIV_REQUIRES lvgl__lvgl nvs_flash log)
idf_build_get_property(python PYTHON)
# strings.h is an output too, so what includes it waits for it. generate.py leaves an unchanged file's date alone, so
# the stamp is what says the step ran.
add_custom_command(OUTPUT "${generated}/stamp"
                   BYPRODUCTS "${generated}/strings.cpp" "${generated}/language/strings.h"
                   COMMAND ${python} "${CMAKE_CURRENT_LIST_DIR}/generate.py" --cpp "${generated}"
                   COMMAND ${CMAKE_COMMAND} -E touch "${generated}/stamp"
                   DEPENDS "${CMAKE_CURRENT_LIST_DIR}/strings.json" "${CMAKE_CURRENT_LIST_DIR}/generate.py"
                   VERBATIM)
add_custom_target(language_strings DEPENDS "${generated}/stamp")
add_dependencies(${COMPONENT_LIB} language_strings)
set_source_files_properties("${generated}/strings.cpp" PROPERTIES GENERATED TRUE)
