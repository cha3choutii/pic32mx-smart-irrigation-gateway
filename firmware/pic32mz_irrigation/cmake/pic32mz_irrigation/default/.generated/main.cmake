include("${CMAKE_CURRENT_LIST_DIR}/rule.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/file.cmake")

set(pic32mz_irrigation_default_library_list )

# Handle files with suffix s, for group default-XC32
if(pic32mz_irrigation_default_default_XC32_FILE_TYPE_assemble)
add_library(pic32mz_irrigation_default_default_XC32_assemble OBJECT ${pic32mz_irrigation_default_default_XC32_FILE_TYPE_assemble})
    pic32mz_irrigation_default_default_XC32_assemble_rule(pic32mz_irrigation_default_default_XC32_assemble)
    list(APPEND pic32mz_irrigation_default_library_list "$<TARGET_OBJECTS:pic32mz_irrigation_default_default_XC32_assemble>")

endif()

# Handle files with suffix S, for group default-XC32
if(pic32mz_irrigation_default_default_XC32_FILE_TYPE_assembleWithPreprocess)
add_library(pic32mz_irrigation_default_default_XC32_assembleWithPreprocess OBJECT ${pic32mz_irrigation_default_default_XC32_FILE_TYPE_assembleWithPreprocess})
    pic32mz_irrigation_default_default_XC32_assembleWithPreprocess_rule(pic32mz_irrigation_default_default_XC32_assembleWithPreprocess)
    list(APPEND pic32mz_irrigation_default_library_list "$<TARGET_OBJECTS:pic32mz_irrigation_default_default_XC32_assembleWithPreprocess>")

endif()

# Handle files with suffix [cC], for group default-XC32
if(pic32mz_irrigation_default_default_XC32_FILE_TYPE_compile)
add_library(pic32mz_irrigation_default_default_XC32_compile OBJECT ${pic32mz_irrigation_default_default_XC32_FILE_TYPE_compile})
    pic32mz_irrigation_default_default_XC32_compile_rule(pic32mz_irrigation_default_default_XC32_compile)
    list(APPEND pic32mz_irrigation_default_library_list "$<TARGET_OBJECTS:pic32mz_irrigation_default_default_XC32_compile>")

endif()

# Handle files with suffix cpp, for group default-XC32
if(pic32mz_irrigation_default_default_XC32_FILE_TYPE_compile_cpp)
add_library(pic32mz_irrigation_default_default_XC32_compile_cpp OBJECT ${pic32mz_irrigation_default_default_XC32_FILE_TYPE_compile_cpp})
    pic32mz_irrigation_default_default_XC32_compile_cpp_rule(pic32mz_irrigation_default_default_XC32_compile_cpp)
    list(APPEND pic32mz_irrigation_default_library_list "$<TARGET_OBJECTS:pic32mz_irrigation_default_default_XC32_compile_cpp>")

endif()

# Handle files with suffix [cC], for group default-XC32
if(pic32mz_irrigation_default_default_XC32_FILE_TYPE_dependentObject)
add_library(pic32mz_irrigation_default_default_XC32_dependentObject OBJECT ${pic32mz_irrigation_default_default_XC32_FILE_TYPE_dependentObject})
    pic32mz_irrigation_default_default_XC32_dependentObject_rule(pic32mz_irrigation_default_default_XC32_dependentObject)
    list(APPEND pic32mz_irrigation_default_library_list "$<TARGET_OBJECTS:pic32mz_irrigation_default_default_XC32_dependentObject>")

endif()


# Main target for this project
add_executable(pic32mz_irrigation_default_image_bXP55oFh ${pic32mz_irrigation_default_library_list})

set_target_properties(pic32mz_irrigation_default_image_bXP55oFh PROPERTIES
    OUTPUT_NAME "default"
    SUFFIX ".elf"
    RUNTIME_OUTPUT_DIRECTORY "${pic32mz_irrigation_default_output_dir}")
target_link_libraries(pic32mz_irrigation_default_image_bXP55oFh PRIVATE ${pic32mz_irrigation_default_default_XC32_FILE_TYPE_link})

# Add the link options from the rule file.
pic32mz_irrigation_default_link_rule( pic32mz_irrigation_default_image_bXP55oFh)

# Add bin2hex target for converting built file to a .hex file.
string(REGEX REPLACE [.]elf$ .hex pic32mz_irrigation_default_image_name_hex ${pic32mz_irrigation_default_image_name})
add_custom_target(pic32mz_irrigation_default_Bin2Hex ALL
    COMMAND ${MP_BIN2HEX} \"${pic32mz_irrigation_default_output_dir}/${pic32mz_irrigation_default_image_name}\"
    BYPRODUCTS ${pic32mz_irrigation_default_output_dir}/${pic32mz_irrigation_default_image_name_hex}
    COMMENT "Convert built file to .hex")
add_dependencies(pic32mz_irrigation_default_Bin2Hex pic32mz_irrigation_default_image_bXP55oFh)



