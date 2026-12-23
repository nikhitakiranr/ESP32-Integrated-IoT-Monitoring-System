# ESP32 Integrated IoT Monitoring System

## Project Overview
This project is an integrated IoT-based monitoring system developed using the ESP32 microcontroller and FreeRTOS. It combines multiple monitoring modules, MQTT communication, real-time data processing, and network failure management into a single system.

The project is implemented and simulated using Wokwi.
## Dataset

The project includes a sample sensor dataset collected from the ESP32-based IoT monitoring system simulated in Wokwi.

The dataset contains six sample records covering three monitoring categories:

- **Medical Data:** Heart rate, SpO₂, body temperature, ECG and blood pressure.
- **Facility Data:** Room temperature, humidity, oxygen level and Air Quality Index (AQI).
- **Electrical Data:** Voltage ADC and current ADC readings.

**Dataset file:** https://drive.google.com/drive/folders/1bCsf7sLdbnvHwPadXoLdG9CIdLnKmL5-?usp=sharing

**Data Source:** Wokwi ESP32 simulation.

**Note:** All readings are simulated values used for project demonstration and testing. They are not real patient or hospital measurements.

## Project Objectives
- Develop a multi-sensor monitoring system using FreeRTOS.
- Implement MQTT-based IoT communication.
- Create separate medical and facility monitoring dashboards.
- Implement simulated dosage monitoring.
- Develop smart hospital bed positioning.
- Implement dynamic sensor sampling.
- Detect network failures and store data during disconnections.

## Tasks Implemented

### Task 1 – Multi-Sensor Monitoring Using FreeRTOS
- Concurrent sensor monitoring.
- FreeRTOS task management.
- Queues and mutexes.
- Watchdog timer implementation.

### Task 2 – Dual-Role IoT Monitoring
- Medical monitoring dashboard.
- Facility management dashboard.
- MQTT-based data communication.
- Data aggregation.

### Task 3 – Simulated Dosage Monitoring
- Simulated dosage selection.
- Status monitoring.
- Normal, warning, and critical alerts.

### Task 4 – Smart Hospital Bed Positioning
- Servo-based bed positioning simulation.
- Manual and automatic positioning.
- Preset positioning angles.

### Task 5 – Dynamic Sensor Sampling
- Adjustable sensor sampling interval.
- Abnormal-condition-based sampling adjustment.

### Task 6 – Network Failure Detection and Offline Buffering
- Wi-Fi and MQTT failure simulation.
- Online, degraded, and offline status monitoring.
- Offline message buffering.
- Automatic reconnection.
- Buffered message synchronisation.

## Technologies Used
- ESP32
- FreeRTOS
- Arduino C++
- MQTT
- Wokwi Simulator
- OLED Display
- Sensors and actuators
- GitHub

## Project Files

| File | Description |
|---|---|
| `sketch.ino` | Complete ESP32 source code |
| `diagram.json` | Wokwi circuit configuration |

## Simulation Platform
The project was developed and tested using Wokwi.

**Wokwi Project:**  
https://wokwi.com/projects/482856261803542529
**Github Repository:**
https://github.com/nikhitakiranr/ESP32-Integrated-IoT-Monitoring-System
**Demo Video:**
https://drive.google.com/file/d/15QddfkqTAytIJOLL8iLo--RvSkn4Z6jk/view?usp=sharing

## Important Note
Medical readings and dosage values in this project are simulated for educational and demonstration purposes only. They are not intended for actual medical use.

## Project Outcome
An integrated ESP32-based IoT monitoring system demonstrating concurrent task execution, MQTT communication, sensor monitoring, automation, and network fault handling.
