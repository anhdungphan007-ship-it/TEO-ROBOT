idf_component_register(SRCS "robot.cpp" "lab.cpp" INCLUDE_DIRS "include")
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)

