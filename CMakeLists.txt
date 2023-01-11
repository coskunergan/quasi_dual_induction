cmake_minimum_required(VERSION 3.15.3)

# Optional: print out extra messages to see what is going on. Comment it to have less verbose messages
set(CMAKE_VERBOSE_MAKEFILE OFF)

# Path to toolchain file. This one has to be before 'project()' below
set(CMAKE_TOOLCHAIN_FILE ${CMAKE_SOURCE_DIR}/arm-none-eabi-gcc.cmake)

# Setup project, output and linker file
project(Project LANGUAGES C CXX ASM)

set(CMAKE_BUILD_TYPE "Debug")
set(EXECUTABLE ${PROJECT_NAME}.elf)
set(LINKER_FILE ${CMAKE_SOURCE_DIR}/libraries/cmsis/cm4/device_support/startup/gcc/linker/AT32F421x8_FLASH.ld)

set(COMPILER_CLASSB_FLASH_END_ADDRES 0x0800FBF0) #64k
#set(COMPILER_CLASSB_FLASH_END_ADDRES 0x08007BF0) #32k
#set(COMPILER_CLASSB_FLASH_END_ADDRES 0x08003BF0) #16k

# Optional: issue a message to be sure it uses the correct toolchain file.
message(STATUS "CMAKE_TOOLCHAIN_FILE is: ${CMAKE_TOOLCHAIN_FILE}")

# List of source files
set(SRC_FILES        
        "libraries/cmsis/cm4/device_support/startup/gcc/startup_at32f421.s"
        "src/main.cpp"    
        "src/quasi_driver.cpp"
        "src/at32f421_clock.c"
        "src/at32f421_int.cpp"
        "src/at32f421_board.c"
        "libraries/drivers/src/at32f421_adc.c"
        "libraries/drivers/src/at32f421_cmp.c"
        "libraries/drivers/src/at32f421_crc.c"
        "libraries/drivers/src/at32f421_crm.c"
        "libraries/drivers/src/at32f421_debug.c"
        "libraries/drivers/src/at32f421_dma.c"
        "libraries/drivers/src/at32f421_ertc.c"
        "libraries/drivers/src/at32f421_exint.c"
        "libraries/drivers/src/at32f421_flash.c"
        "libraries/drivers/src/at32f421_gpio.c"
        "libraries/drivers/src/at32f421_i2c.c"
        "libraries/drivers/src/at32f421_misc.c"
        "libraries/drivers/src/at32f421_pwc.c"
        "libraries/drivers/src/at32f421_scfg.c"
        "libraries/drivers/src/at32f421_spi.c"
        "libraries/drivers/src/at32f421_tmr.c"
        "libraries/drivers/src/at32f421_usart.c"
        "libraries/drivers/src/at32f421_wdt.c"
        "libraries/drivers/src/at32f421_wwdt.c"
        "libraries/cmsis/cm4/device_support/system_at32f421.c"
        "middlewares/freertos/source/croutine.c"
        "middlewares/freertos/source/event_groups.c"
        "middlewares/freertos/source/list.c"
        "middlewares/freertos/source/queue.c"
        "middlewares/freertos/source/stream_buffer.c"
        "middlewares/freertos/source/tasks.c"
        "middlewares/freertos/source/timers.c"
        "middlewares/freertos/source/portable/memmang/heap_4.c"
        "middlewares/freertos/source/portable/GCC/ARM_CM3/port.c"
        "middlewares/modbus/lib_modbus.c"
        "middlewares/modbus/hw_modbus.c"
        "middlewares/modbus/modbus/rtu/mbcrc.c"
        "middlewares/modbus/modbus/rtu/mbrtu.c"
        "middlewares/modbus/port/portevent.c"
        "middlewares/modbus/port/portserial.c"
        "middlewares/modbus/port/porttimer.c"
        "middlewares/modbus/port/portother.c"
        "middlewares/modbus/modbus/mb.c"
        "middlewares/modbus/modbus/functions/mbutils.c"        
        "middlewares/modbus/modbus/functions/mbfuncholding.c"
        "middlewares/modbus/modbus/functions/mbfuncinput.c"        
        "middlewares/modbus/modbus/functions/mbfunccoils.c"        
        "middlewares/modbus/modbus/functions/mbfuncother.c"            
        )

# Build the executable based on the source files
add_executable(${EXECUTABLE} ${SRC_FILES})

# List of compiler defines, prefix with -D compiler option
target_compile_definitions(${EXECUTABLE} PRIVATE
        -D ARM_MATH_CM4=true
        -D USE_STDPERIPH_DRIVER
        -D AT32F421K8T7
        -D AT_START_F421_V1
	-D COMPILER_CLASSB_FLASH_END_ADDRES=${COMPILER_CLASSB_FLASH_END_ADDRES}   		
        )

# List of includ directories
target_include_directories(${EXECUTABLE} PRIVATE
        "inc"
        "libraries/drivers/inc"
        "libraries/cmsis/cm4/device_support"
        "libraries/cmsis/cm4/core_support"
        "libraries/cmsis/cm4/device_support/startup/gcc"
        "middlewares/freertos/source/include"
        "middlewares/freertos/source/portable/memmang"
        "middlewares/freertos/source/portable/GCC/ARM_CM4F"
        "middlewares/CMSIS/Include"
        "middlewares/modbus/include"
        "middlewares/modbus/port"
        "middlewares/modbus/rtu"
        "middlewares/modbus"        
        )

# Compiler options
target_compile_options(${EXECUTABLE} PRIVATE
        -mcpu=cortex-m4
        -mthumb
        -O1
        -g3 -MD -MP -MQ  
        -Wall -Wstrict-prototypes -Wmissing-prototypes -Wpointer-arith -std=gnu99 
        -fno-strict-aliasing -ffunction-sections -fdata-sections -Wchar-subscripts -Wcomment -Wformat=2 -Wimplicit-int -Wmain 
        -Wparentheses -Wsequence-point -Wreturn-type -Wswitch -Wtrigraphs -Wunused -Wuninitialized -Wunknown-pragmas -Wfloat-equal 
        -Wundef -Wshadow -Wbad-function-cast -Wwrite-strings -Wsign-compare -Waggregate-return -Wmissing-declarations -Wformat 
        -Wmissing-format-attribute -Wno-deprecated-declarations -Wpacked -Wredundant-decls 
        -Wlong-long -Wunreachable-code --param max-inline-insns-single=500 -Dprintf=iprintf     
        -Werror-implicit-function-declaration
        )                

# Linker options
target_link_options(${EXECUTABLE} PRIVATE
        -T${LINKER_FILE}
        -mcpu=cortex-m4
        -mthumb
        ##-mfpu=none
        ##-mfloat-abi=none
        -specs=rdimon.specs -lgcc -lc -lm -lrdimon
        -Wl,--gc-sections
        -Wl,-Map=${PROJECT_NAME}.map,--cref
        -Wl,--entry=Reset_Handler
        -Xlinker -print-memory-usage -Xlinker
        )

# Optional: Print executable size as part of the post build process
add_custom_command(TARGET ${EXECUTABLE}
        POST_BUILD
        COMMAND ${CMAKE_SIZE_UTIL} ${EXECUTABLE}
        COMMAND ${CMAKE_OBJCOPY} -O srec --srec-len=64 ${EXECUTABLE} ${PROJECT_NAME}.s19
        COMMAND ${CMAKE_OBJCOPY} -O ihex ${EXECUTABLE} ${PROJECT_NAME}.hex
        COMMAND ${CMAKE_OBJCOPY} -O binary ${EXECUTABLE} ${PROJECT_NAME}.bin
        COMMAND ../Output/srec_cat.exe ${PROJECT_NAME}.s19 -crop 0x08000000 ${COMPILER_CLASSB_FLASH_END_ADDRES} 
        -fill 0xFF 0x08000000 ${COMPILER_CLASSB_FLASH_END_ADDRES} -crc16-l-e ${COMPILER_CLASSB_FLASH_END_ADDRES}  
        -o ../Output/Project.hex -intel -address-length=4)
        