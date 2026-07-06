set(DEPENDENT_MP_BIN2HEXpic32mz_irrigation_default_bXP55oFh "c:/Program Files/Microchip/xc32/v5.10/bin/xc32-bin2hex.exe")
set(DEPENDENT_DEPENDENT_TARGET_ELFpic32mz_irrigation_default_bXP55oFh ${CMAKE_CURRENT_LIST_DIR}/../../../../out/pic32mz_irrigation/default.elf)
set(DEPENDENT_TARGET_DIRpic32mz_irrigation_default_bXP55oFh ${CMAKE_CURRENT_LIST_DIR}/../../../../out/pic32mz_irrigation)
set(DEPENDENT_BYPRODUCTSpic32mz_irrigation_default_bXP55oFh ${DEPENDENT_TARGET_DIRpic32mz_irrigation_default_bXP55oFh}/${sourceFileNamepic32mz_irrigation_default_bXP55oFh}.c)
add_custom_command(
    OUTPUT ${DEPENDENT_TARGET_DIRpic32mz_irrigation_default_bXP55oFh}/${sourceFileNamepic32mz_irrigation_default_bXP55oFh}.c
    COMMAND ${DEPENDENT_MP_BIN2HEXpic32mz_irrigation_default_bXP55oFh} --image ${DEPENDENT_DEPENDENT_TARGET_ELFpic32mz_irrigation_default_bXP55oFh} --image-generated-c ${sourceFileNamepic32mz_irrigation_default_bXP55oFh}.c --image-generated-h ${sourceFileNamepic32mz_irrigation_default_bXP55oFh}.h --image-copy-mode ${modepic32mz_irrigation_default_bXP55oFh} --image-offset ${addresspic32mz_irrigation_default_bXP55oFh} 
    WORKING_DIRECTORY ${DEPENDENT_TARGET_DIRpic32mz_irrigation_default_bXP55oFh}
    DEPENDS ${DEPENDENT_DEPENDENT_TARGET_ELFpic32mz_irrigation_default_bXP55oFh})
add_custom_target(
    dependent_produced_source_artifactpic32mz_irrigation_default_bXP55oFh 
    DEPENDS ${DEPENDENT_TARGET_DIRpic32mz_irrigation_default_bXP55oFh}/${sourceFileNamepic32mz_irrigation_default_bXP55oFh}.c
    )
