set(module_name "camerafit_test")

add_executable(${module_name} WIN32
    ${module_name}.cpp
)

target_link_libraries(${module_name} PRIVATE
    qmluitestlib
)
