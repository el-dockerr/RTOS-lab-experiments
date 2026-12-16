# PUS-CCSDS-RTOS Software Lab

- freertos/lab1_sensor_tm.c, freertos/lab2_priority_inversion.c: replace main_blinky.c in the FreeRTOS demo CORTEX_MPS2_QEMU_IAR_GCC (see Lab 0)
- rta.py: Lab 3, schedulability (python3 rta.py)
- ringbuffer.cpp: Lab 4 (clang++ -std=c++20 -O2 -pthread ringbuffer.cpp -o ringbuffer)
- pus.cpp: Lab 5 (clang++ -std=c++20 -O2 -Wall pus.cpp -o pus)
- edac.cpp: Lab 6 (clang++ -std=c++20 -O2 -Wall edac.cpp -o edac)
- fdir.cpp: Lab 7 (clang++ -std=c++20 -O2 -Wall fdir.cpp -o fdir)
- star_id.py: Lab 8 (needs numpy)
- bdot.py: Lab 9 (needs numpy)


# Setup

## Apple dev tools (clang++, make, git)
`xcode-select --install`

## Emulator, ARM cross compiler, build tools, Python
```
brew install qemu cmake python
brew install --cask gcc-arm-embedded
```

## Python virtual environment
```
python3 -m venv .venv && source .venv/bin/activate
pip install numpy
```

## FreeRTOS
```
git clone --depth 1 https://github.com/FreeRTOS/FreeRTOS.git
cd FreeRTOS
git submodule update --init --depth 1 FreeRTOS/Source # Kernel only
git submodule update --init FreeRTOS-Plus/Source/FreeRTOS-Plus-Trace
ls FreeRTOS/Source/tasks.c # must exist
```
## Test and run FreeRTOS demo
```
cd FreeRTOS/FreeRTOS/Demo/CORTEX_MPS2_QEMU_IAR_GCC/build/gcc
make
qemu-system-arm -machine mps2-an385 -cpu cortex-m3 \
-kernel ./output/RTOSDemo.out \
-monitor none -nographic -serial stdio
```