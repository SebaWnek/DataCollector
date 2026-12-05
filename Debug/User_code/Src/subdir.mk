################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (14.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../User_code/Src/encoders.c \
../User_code/Src/fdcan.c 

OBJS += \
./User_code/Src/encoders.o \
./User_code/Src/fdcan.o 

C_DEPS += \
./User_code/Src/encoders.d \
./User_code/Src/fdcan.d 


# Each subdirectory must supply rules for building sources it contributes
User_code/Src/%.o User_code/Src/%.su User_code/Src/%.cyclo: ../User_code/Src/%.c User_code/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32G474xx -c -I../Core/Inc -I../Drivers/STM32G4xx_HAL_Driver/Inc -I../Drivers/STM32G4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32G4xx/Include -I../Drivers/CMSIS/Include -I../USB_Device/App -I../USB_Device/Target -I../Middlewares/ST/STM32_USB_Device_Library/Core/Inc -I../Middlewares/ST/STM32_USB_Device_Library/Class/CDC/Inc -I"C:/Users/sebaw/OneDrive/Robotic arm/Software/G4/DataCollector/User_code/Inc" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -ftls-model=local-exec -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-User_code-2f-Src

clean-User_code-2f-Src:
	-$(RM) ./User_code/Src/encoders.cyclo ./User_code/Src/encoders.d ./User_code/Src/encoders.o ./User_code/Src/encoders.su ./User_code/Src/fdcan.cyclo ./User_code/Src/fdcan.d ./User_code/Src/fdcan.o ./User_code/Src/fdcan.su

.PHONY: clean-User_code-2f-Src

