SHELL := /bin/sh

CXX ?= c++
CC ?= cc
BUILD_DIR ?= build

CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic

COMMON_INCLUDES := -Icommon -Igateway/include
FIRMWARE_INCLUDES := -Ifirmware/freertos_nodes/include -Icommon

GATEWAY_SOURCES := \
	gateway/src/can_frame.cpp \
	gateway/src/config.cpp \
	gateway/src/device_node.cpp \
	gateway/src/event_log.cpp \
	gateway/src/fault_injector.cpp \
	gateway/src/gateway_types.cpp \
	gateway/src/gem_service.cpp \
	gateway/src/gateway_controller.cpp \
	gateway/src/recipe.cpp \
	gateway/src/secs_item.cpp \
	gateway/src/main.cpp

FIRMWARE_SOURCES := \
	firmware/freertos_nodes/src/node_supervisor.c \
	firmware/freertos_nodes/src/axis_node.c \
	firmware/freertos_nodes/src/servo_node.c \
	firmware/freertos_nodes/src/pump_node.c \
	firmware/freertos_nodes/src/flow_controller_node.c \
	firmware/freertos_nodes/src/pressure_sensor_node.c \
	firmware/freertos_nodes/src/temperature_sensor_node.c \
	firmware/freertos_nodes/src/rf_generator_node.c

GATEWAY_OBJECTS := $(GATEWAY_SOURCES:%.cpp=$(BUILD_DIR)/%.o)
FIRMWARE_OBJECTS := $(FIRMWARE_SOURCES:%.c=$(BUILD_DIR)/%.o)

.PHONY: all gateway firmware-smoke test replay rf-replay secs-test clean

all: gateway firmware-smoke

gateway: $(BUILD_DIR)/gateway-sim

firmware-smoke: $(FIRMWARE_OBJECTS)

$(BUILD_DIR)/gateway-sim: $(GATEWAY_OBJECTS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(GATEWAY_OBJECTS) -o $@

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(COMMON_INCLUDES) -c $< -o $@

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(FIRMWARE_INCLUDES) -c $< -o $@

test: all
	./scripts/run_smoke.sh

secs-test: gateway
	./scripts/run_secs_validation.sh

replay: gateway
	$(BUILD_DIR)/gateway-sim \
		--config configs/bench.cfg \
		--recipe recipes/axis_flow_recipe.csv \
		--fault configs/fault_profiles/replay_faults.csv \
		--log $(BUILD_DIR)/fault-replay-events.jsonl

rf-replay: gateway
	$(BUILD_DIR)/gateway-sim \
		--config configs/bench.cfg \
		--recipe recipes/axis_flow_recipe.csv \
		--fault configs/fault_profiles/rf_generator_trip.csv \
		--log $(BUILD_DIR)/rf-generator-trip-events.jsonl

clean:
	rm -rf $(BUILD_DIR)
