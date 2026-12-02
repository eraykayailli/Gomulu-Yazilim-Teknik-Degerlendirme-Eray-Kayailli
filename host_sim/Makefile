# PC uzerinde test / simulasyon
#   make test   -> birim testleri
#   make sim    -> senaryo simulasyonu (UART ciktisinin aynisi)
#   make all    -> ikisi birden

CC      ?= gcc
CFLAGS  := -std=c11 -Wall -Wextra -Werror -O2 -I../firmware/Core/Inc
LOGIC   := ../firmware/Core/Src/fire_alarm.c ../firmware/Core/Src/sim_scenario.c

all: test sim

test_fire_alarm: test_fire_alarm.c $(LOGIC)
	$(CC) $(CFLAGS) -o $@ $^

host_sim: host_sim.c $(LOGIC)
	$(CC) $(CFLAGS) -o $@ $^

test: test_fire_alarm
	./test_fire_alarm

sim: host_sim
	./host_sim

clean:
	rm -f test_fire_alarm host_sim test_fire_alarm.exe host_sim.exe

.PHONY: all test sim clean
