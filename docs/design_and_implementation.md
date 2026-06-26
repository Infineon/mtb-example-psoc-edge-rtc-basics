[Click here](../README.md) to view the README.

## Design and implementation

The design of this application is minimalistic to get started with code examples on PSOC&trade; Edge MCU devices. All PSOC&trade; Edge E84 MCU applications have a dual-CPU three-project structure to develop code for the CM33 and CM55 cores. The CM33 core has two separate projects for the secure processing environment (SPE) and non-secure processing environment (NSPE). A project folder consists of various subfolders, each denoting a specific aspect of the project. The three project folders are as follows:

**Table 1. Application projects**

Project | Description
--------|------------------------
*proj_cm33_s* | Project for CM33 secure processing environment (SPE)
*proj_cm33_ns* | Project for CM33 non-secure processing environment (NSPE)
*proj_cm55* | CM55 project

<br>

In this code example, at device reset, the secured boot process starts from the ROM boot with the secured enclave (SE) as the root of trust (RoT). From the secured enclave, the boot flow is passed on to the system CPU subsystem where the secure CM33 application starts. After all necessary secure configurations, the flow is passed on to the non-secure CM33 application. Resource initialization for this example is performed by this CM33 non-secure project. It configures the system clocks, pins, clock to peripheral connections, and other platform resources. It then enables the CM55 core using the `Cy_SysEnableCM55()` function and the CM55 core is subsequently put to DeepSleep mode.

This code example features the RTC resource and one UART resource. The RTC resource provides time and date information, such as second, minute, hour, day of the week, date, month, and year. The time and date information are updated every second with automatic leap-year compensation performed by the RTC hardware block.

> **Note:** The KIT_PSE84_HMI has no internal WCO loaded. Instead, the 32.768 kHz clock is provided directly to its WCO input pin from the MFP pin of the MCP7940N.

The CPU waits for the line feed (LF) or the carriage return (CR) character from the serial terminal. When it is received, the code parses the commands that have been sent:

- If the input command is `1`, it updates the RTC with the new date and time

- If the input command is `2`, it enters the sub-menu where you can configure the DST feature using the following inputs:

    - If the input command is `1` in the sub-menu, it updates the RTC, when DST should start and end

    - If the input command is `2` in the sub-menu, it disables the DST feature

    - If the input command is `3` in the sub menu, it quits the DST configuration

The application uses the RTC resource from the **Peripheral Driver layer** (PDL) to read or update the RTC peripheral.

An RTC board support package (BSP) resource is configured as a pointer to an RTC object whose contents are initialized by the `Cy_RTC_Init` function that powers up the RTC in preparation for access.

The current time and date can be read from the RTC peripheral using the `Cy_RTC_GetDateAndTime` function. Similarly, the `Cy_RTC_SetDateAndTimeDirect` function is used to write the specified time and date to the RTC peripheral.

In addition to these methods, the DST feature can be configured using the following functions:

- `set_dst_feature`: To enable the DST feature. Internally uses RTC PDL functions

- `Cy_RTC_EnableDstTime`: To set DST start and end time

- `Cy_RTC_GetDstStatus`: To check if DST is currently active