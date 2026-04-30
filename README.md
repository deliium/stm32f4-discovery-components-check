# STM32F4-Discovery (STM32F407VG) ITM heartbeat

## Target MCU
- MCU: STM32F407VGTx
- Board: STM32F4-Discovery
- Debugger: ST-Link V2

## OpenOCD
- Interface: interface/stlink.cfg
- Target: target/stm32f4x.cfg

## Build
```
make
```

## Flash
```
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program blink.elf verify reset exit"
```

## ITM/SWO
- Transport: ITM (SWO via ST-Link)
- CPU Frequency: 16000000
- SWO Frequency: 2000000
- Target: stm32f4x

## Capture ITM output
Use helper script (program + start SWO + decode ITM port 0):
```
./tools/itm_capture.sh blink.elf
```

Environment overrides:
```
TRACECLK_HZ=16000000 SWO_HZ=2000000 ITM_PORT=0 ./tools/itm_capture.sh blink.elf
```

Manual decoder only (if you already configured OpenOCD/TPIU):
```
python3 tools/itm_decode.py --fifo /tmp/itm.fifo --port 0
```
