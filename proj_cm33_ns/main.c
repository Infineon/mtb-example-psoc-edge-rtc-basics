/*******************************************************************************
* File Name        : main.c
*
* Description      : This source file contains the main routine for non-secure
*                    application in the CM33 CPU
*
* Related Document : See README.md
*
********************************************************************************
* Copyright 2023-2025, Cypress Semiconductor Corporation (an Infineon company) or
* an affiliate of Cypress Semiconductor Corporation.  All rights reserved.
*
* This software, including source code, documentation and related
* materials ("Software") is owned by Cypress Semiconductor Corporation
* or one of its affiliates ("Cypress") and is protected by and subject to
* worldwide patent protection (United States and foreign),
* United States copyright laws and international treaty provisions.
* Therefore, you may use this Software only as provided in the license
* agreement accompanying the software package from which you
* obtained this Software ("EULA").
* If no EULA applies, Cypress hereby grants you a personal, non-exclusive,
* non-transferable license to copy, modify, and compile the Software
* source code solely for use in connection with Cypress's
* integrated circuit products.  Any reproduction, modification, translation,
* compilation, or representation of this Software except as specified
* above is prohibited without the express written permission of Cypress.
*
* Disclaimer: THIS SOFTWARE IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND,
* EXPRESS OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, NONINFRINGEMENT, IMPLIED
* WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE. Cypress
* reserves the right to make changes to the Software without notice. Cypress
* does not assume any liability arising out of the application or use of the
* Software or any product or circuit described in the Software. Cypress does
* not authorize its products for use in any products where a malfunction or
* failure of the Cypress product may reasonably be expected to result in
* significant property damage, injury or death ("High Risk Product"). By
* including Cypress's product in a High Risk Product, the manufacturer
* of such system or application assumes all risk of such use and in doing
* so agrees to indemnify Cypress against all liability.
*******************************************************************************/

/*******************************************************************************
* Header Files
*******************************************************************************/
#include "retarget_io_init.h"
#include "string.h"
#include "time.h"

/*******************************************************************************
* Macros
*******************************************************************************/
/* in milliseconds */
#define UART_TIMEOUT_MS         (10U)  

/* in milliseconds */
#define INPUT_TIMEOUT_MS        (120000U) 

#define STRING_BUFFER_SIZE      (80U)

/* Available commands */
#define RTC_CMD_SET_DATE_TIME   ('1')
#define RTC_CMD_CONFIG_DST      ('2')

#define RTC_CMD_ENABLE_DST      ('1')
#define RTC_CMD_DISABLE_DST     ('2')
#define RTC_CMD_QUIT_CONFIG_DST ('3')

#define FIXED_DST_FORMAT        ('1')
#define RELATIVE_DST_FORMAT     ('2')

/* Macro used for checking validity of user input */
#define MIN_SPACE_KEY_COUNT     (5U)

/* Structure tm stores years since 1900 */
#define TM_YEAR_BASE            (1900U)

#define RTC_CENTURY             (2000U)

/* Maximum value of seconds and minutes */
#define MAX_SEC_OR_MIN          (60U)

/* Maximum value of hours definition */
#define MAX_HOURS_24H           (23U)

/* Month per year definition */
#define MONTHS_PER_YEAR         (12U)

/* Days per week definition */
#define DAYS_PER_WEEK           (7U)

/* Days in month */
#define DAYS_IN_JANUARY         (31U)  /* Number of days in January */
#define DAYS_IN_FEBRUARY        (28U)  /* Number of days in February */
#define DAYS_IN_MARCH           (31U)  /* Number of days in March */
#define DAYS_IN_APRIL           (30U)  /* Number of days in April */
#define DAYS_IN_MAY             (31U)  /* Number of days in May */
#define DAYS_IN_JUNE            (30U)  /* Number of days in June */
#define DAYS_IN_JULY            (31U)  /* Number of days in July */
#define DAYS_IN_AUGUST          (31U)  /* Number of days in August */
#define DAYS_IN_SEPTEMBER       (30U)  /* Number of days in September */
#define DAYS_IN_OCTOBER         (31U)  /* Number of days in October */
#define DAYS_IN_NOVEMBER        (30U)  /* Number of days in November */
#define DAYS_IN_DECEMBER        (31U)  /* Number of days in December */

/* Flags to indicate the if the entered time is valid */
typedef enum
{
    DST_DISABLED_FLAG         = 0U,
    DST_VALID_START_TIME_FLAG = 1U,
    DST_VALID_END_TIME_FLAG   = 2U,
    DST_ENABLED_FLAG          = 3U,
} dst_flag_status_t;

/* Macro to validate seconds parameter */
#define IS_SEC_VALID(sec) ((sec) <= MAX_SEC_OR_MIN)

/* Macro to validate minutes parameters */
#define IS_MIN_VALID(min) ((min) <= MAX_SEC_OR_MIN)

/* Macro to validate hour parameter */
#define IS_HOUR_VALID(hour) ((hour) <= MAX_HOURS_24H)

/* Macro to validate month parameter */
#define IS_MONTH_VALID(month) (((month) > 0U) && ((month) <= MONTHS_PER_YEAR))

/* Macro to validate the year value */
#define IS_YEAR_VALID(year) ((year) > 0U)

/* Checks whether the year passed through the parameter is leap or not */
#define IS_LEAP_YEAR(year) \
(((0U == (year % 4UL)) && (0U != (year % 100UL))) || (0U == (year % 400UL)))

#define RTC_ACCESS_RETRY_COUNT      (500U)
#define RTC_RETRY_DELAY_MS          (5U)
#define LSB_MASK                    (0x000000FF)

/* The timeout value in microsecond used to wait for core to be booted */
#define CM55_BOOT_WAIT_TIME_USEC    (10U)

#define CM55_APP_BOOT_ADDR          (CYMEM_CM33_0_m55_nvm_START + \
                                        CYBSP_MCUBOOT_HEADER_SIZE)


/*******************************************************************************
* Global Variables
*******************************************************************************/
dst_flag_status_t dst_data_flag = DST_DISABLED_FLAG;


/*******************************************************************************
* Function Name: validate_date_time
********************************************************************************
* Summary:
*  This function validates date and time value.
*
* Parameters:
*  uint32_t sec     : The second valid range is [0-59].
*  uint32_t min     : The minute valid range is [0-59].
*  uint32_t hour    : The hour valid range is [0-23].
*  uint32_t date    : The date valid range is [1-31], if the month of February
*                     is selected as the Month parameter, then the valid range
*                     is [0-29].
*  uint32_t month   : The month valid range is [1-12].
*  uint32_t year    : The year valid range is [> 0].
*
* Return:
*  false - invalid ; true - valid
*
*******************************************************************************/
bool validate_date_time(int sec, int min, int hour, int mday,
                                    int month, int year)
{
    static const uint8_t days_in_month_table[MONTHS_PER_YEAR] =
        {
            DAYS_IN_JANUARY,
            DAYS_IN_FEBRUARY,
            DAYS_IN_MARCH,
            DAYS_IN_APRIL,
            DAYS_IN_MAY,
            DAYS_IN_JUNE,
            DAYS_IN_JULY,
            DAYS_IN_AUGUST,
            DAYS_IN_SEPTEMBER,
            DAYS_IN_OCTOBER,
            DAYS_IN_NOVEMBER,
            DAYS_IN_DECEMBER,
        };

    uint8_t days_in_month;

    bool rslt = IS_SEC_VALID(sec) & IS_MIN_VALID(min) &
                IS_HOUR_VALID(hour) & IS_MONTH_VALID(month) &
                IS_YEAR_VALID(year);

    if (rslt)
    {
        days_in_month = days_in_month_table[month - 1];

        if (IS_LEAP_YEAR(year) && (month == 2))
        {
            days_in_month++;
        }

        rslt &= (mday > 0U) && (mday <= days_in_month);
    }

    return rslt;
}


/*******************************************************************************
* Function Name: get_day_of_week
********************************************************************************
* Summary:
*  Returns a day of the week for a year, month, and day of month that are passed
*  through parameters. Zeller's congruence is used to calculate the day of
*  the week. See https://en.wikipedia.org/wiki/Zeller%27s_congruence for more
*  details.
*
*  Note: In this algorithm January and February are counted as months 13 and 14
*  of the previous year.
*
* Parameter:
*  int day          : The day of the month, Valid range 1..31.
*  int month        : The month of the year
*  int year         : The year value. Valid range non-zero value.
*
* Return:
*  Returns a day of the week (0 = Sunday, 1 = Monday, ., 6 = Saturday)
*
*******************************************************************************/
int get_day_of_week(int day, int month, int year)
{
    int ret;
    int k = 0;
    int j = 0;
    if (month < CY_RTC_MARCH)
    {
        month += CY_RTC_MONTHS_PER_YEAR;
        year--;
    }

    k = (year % 100);
    j = (year / 100);
    ret=(day + (13 * (month + 1) / 5) + k + (k / 4) + (j / 4) + (5 * j)) % DAYS_PER_WEEK;
    ret = ((ret + 6) % DAYS_PER_WEEK);
    return ret;
}


/*******************************************************************************
* Function Name: get_week_of_month
********************************************************************************
* Summary:
*  Returns week number of the month for a year and a month that are passed
*  through parameters.
*
* Parameter:
*  int day          : The day of the month, Valid range 1..31.
*  int month        : The month of the year
*  int year         : The year value. Valid range non-zero value.
*
* Return:
*  Returns a week of the month (0 to 5)
*
*******************************************************************************/
int get_week_of_month(int day, int month, int year)
{
    int count = 0, day_of_week = 0, weekend_day = 0;

    day_of_week = get_day_of_week(1, month, year);
    weekend_day = 7 - day_of_week;
    while (day > weekend_day)
    {
        count++;
        weekend_day += 7;
    }

    return count;
}


/*******************************************************************************
* Function Name: fetch_time_data
********************************************************************************
* Summary:
*  Function fetches data entered by the user through UART and stores it in the
*  buffer which is passed through parameters. The function also counts number of
*  spaces in the recieved data and stores in the variable, whose address are
*  passsed as parameter.
*
* Parameter:
*  char* buffer        : Buffer to store the fetched data
*  uint32_t timeout_ms : Maximum allowed time (in milliseconds) for the function
*  uint32_t* space_count : The number of spaces present in the fetched data.
*
* Return:
*  Returns the status of the getc request
*
*******************************************************************************/
void fetch_time_data(char *buffer, uint32_t timeout_ms,
                                    uint32_t *space_count)
{
    uint32_t index = 0;
    uint32_t uart_data;
    uint8_t ch = 0;
    *space_count = 0;

    while (index < STRING_BUFFER_SIZE)
    {
        if (timeout_ms <= UART_TIMEOUT_MS)
        {
            printf("Timeout\r\n");
            break;
        }
        do
        {
            uart_data = Cy_SCB_UART_Get(CYBSP_DEBUG_UART_HW);
        } while(CY_SCB_UART_RX_NO_DATA == uart_data);

        ch = (LSB_MASK & uart_data);
        if ('\n' == ch || '\r' == ch )
        {
            break;
        }
        else if (' ' == ch )
        {
            (*space_count)++;
        }

        buffer[index] = ch;
        Cy_SCB_UART_Put(CYBSP_DEBUG_UART_HW, ch);
        index++;

        timeout_ms -= UART_TIMEOUT_MS;
    }
    printf("\n\r");
}


/*******************************************************************************
* Function Name: set_new_time
********************************************************************************
* Summary:
*  This functions takes the user input and sets the new date and time.
*
* Parameter:
*  uint32_t timeout_ms : Maximum allowed time (in milliseconds) for the
*  function
*
* Return :
*  void
*******************************************************************************/
void set_new_time(uint32_t timeout_ms)
{
    cy_en_rtc_status_t rtc_status;
    char buffer[STRING_BUFFER_SIZE] = {0};
    uint32_t space_count = 0;

    /* Variables used to store date and time information */
    int mday, month, year, sec, min, hour;

    printf("\rEnter time in \"HH MM SS dd mm yyyy\" format \r\n");
    fetch_time_data(buffer, timeout_ms, &space_count);

    if (MIN_SPACE_KEY_COUNT != space_count)
    {
        printf("\rInvalid values! Please enter the"
                "values in specified format\r\n");
    }
    else
    {
        sscanf(buffer, "%d %d %d %d %d %d",
                &hour, &min, &sec,
                &mday, &month, &year);

        if (validate_date_time(sec, min, hour, mday, month, year))
        {
            rtc_status = Cy_RTC_SetDateAndTimeDirect(sec, min, hour, 
                                                        mday, month,
                                                            year - RTC_CENTURY);
            if (CY_RTC_SUCCESS  == rtc_status)
            {
                printf("\rRTC time updated\r\n\n");
            }
            else
            {
                handle_app_error();
            }
        }
        else
        {
            printf("\rInvalid values! Please enter the values in specified"
                    " format\r\n");
        }
    }
}


/*******************************************************************************
* Function Name: set_dst_feature
********************************************************************************
* Summary:
*  This functions takes the user input ,sets the dst start/end date and time,
*  and then enables the DST feature.
*
* Parameter:
*  uint32_t timeout_ms : Maximum allowed time (in milliseconds) for the
*  function
*
* Return:
*  void
*******************************************************************************/
void set_dst_feature(uint32_t timeout_ms)
{
    uint32_t uart_data;
    uint8_t dst_cmd = 0;
    char dst_start_buffer[STRING_BUFFER_SIZE] = {0};
    char dst_end_buffer[STRING_BUFFER_SIZE] = {0};
    uint32_t space_count = 0;

    /* Variables used to store DST start and end time information */
    static cy_stc_rtc_dst_format_t  dst_start_time, dst_end_time;
    static cy_stc_rtc_dst_t dst_config;
    cy_stc_rtc_config_t curr_date_time;
    cy_en_rtc_status_t rtc_status;

    /* Variables used to store date and time information */
    int mday = 0;
    int month = 0; 
    int year = 0;
    int sec = 0;
    int min = 0;
    int hour = 0;
    uint8_t fmt = 0;

    if (DST_ENABLED_FLAG == dst_data_flag)
    {
        Cy_RTC_GetDateAndTime(&curr_date_time);

        if (Cy_RTC_GetDstStatus(&dst_config, &curr_date_time))
        {
            printf("\rCurrent DST Status :: Active\r\n\n");
        }
        else
        {
            printf("\rCurrent DST Status :: Inactive\r\n\n");
        }
    }
    else
    {
        printf("\rCurrent DST Status :: Disabled\r\n\n");
    }

    /* Display available commands */
    printf("Available DST commands \r\n");
    printf("1 : Enable DST feature\r\n");
    printf("2 : Disable DST feature\r\n");
    printf("3 : Quit DST Configuration\r\n\n");

    do
    {
        uart_data = Cy_SCB_UART_Get(CYBSP_DEBUG_UART_HW);
    } while(CY_SCB_UART_RX_NO_DATA == uart_data);

    if (CY_SCB_UART_RX_NO_DATA != uart_data)
    {
        dst_cmd = (LSB_MASK & uart_data);
        if (RTC_CMD_ENABLE_DST == dst_cmd)
        {
            /* Get DST start time information */
            printf("Enter DST format \r\n");
            printf("1 : Fixed DST format\r\n");
            printf("2 : Relative DST format\r\n\n");

            do
            {
                uart_data = Cy_SCB_UART_Get(CYBSP_DEBUG_UART_HW);
            } while(CY_SCB_UART_RX_NO_DATA == uart_data);

            if (CY_SCB_UART_RX_NO_DATA != uart_data)
            {
                fmt = (LSB_MASK & uart_data);
                printf("Enter DST start time in \"HH MM SS dd mm yyyy\" format\r\n");
                fetch_time_data(dst_start_buffer, timeout_ms,
                                                            &space_count);
                if (MIN_SPACE_KEY_COUNT != space_count)
                {
                    printf("\rInvalid values! Please enter "
                    "the values in specified format\r\n");
                }
                else
                {
                    sscanf(dst_start_buffer, "%d %d %d %d %d %d",
                            &hour, &min, &sec,
                            &mday, &month, &year);

                    if((validate_date_time(sec, min, hour, mday, month, year))&&
                    ((FIXED_DST_FORMAT == fmt) || (RELATIVE_DST_FORMAT == fmt)))
                    {
                        dst_start_time.format =
                        (FIXED_DST_FORMAT == fmt) ? CY_RTC_DST_FIXED :
                                                        CY_RTC_DST_RELATIVE;
                        dst_start_time.hour = hour;
                        dst_start_time.month = month;
                        dst_start_time.dayOfWeek =
                        (FIXED_DST_FORMAT == fmt) ? 1 :
                                            get_day_of_week(mday, month, year);
                        dst_start_time.dayOfMonth =
                        (FIXED_DST_FORMAT == fmt) ? mday : 1;
                        dst_start_time.weekOfMonth =
                        (FIXED_DST_FORMAT == fmt) ? 1 :
                                        get_week_of_month(mday, month, year);
                        /* Update flag value to indicate that a
                            valid DST start time information has been received*/
                        dst_data_flag = DST_VALID_START_TIME_FLAG;
                    }
                    else
                    {
                        printf("\rInvalid values! Please enter the values"
                                    " in specified format\r\n");
                    }
                }
            }

            if (DST_VALID_START_TIME_FLAG == dst_data_flag)
            {
                /* Get DST end time information,
                iff a valid DST start time information is received */
                printf("Enter DST end time "
                " in \"HH MM SS dd mm yyyy\" format\r\n");

                fetch_time_data(dst_end_buffer, timeout_ms,
                                        &space_count);

                if (MIN_SPACE_KEY_COUNT != space_count)
                {
                    printf("\rInvalid values! Please"
                    "enter the values in specified format\r\n");
                }
                else
                {
                    sscanf(dst_end_buffer, "%d %d %d %d %d %d",
                            &hour, &min, &sec,
                            &mday, &month, &year);

                    if((validate_date_time(sec,min,hour,mday,month,year))&&
                        ((FIXED_DST_FORMAT == fmt) ||
                        (RELATIVE_DST_FORMAT == fmt)))
                    {
                        dst_end_time.format = (FIXED_DST_FORMAT == fmt)?
                            CY_RTC_DST_FIXED : CY_RTC_DST_RELATIVE;
                        dst_end_time.hour = hour;
                        dst_end_time.month = month;
                        dst_end_time.dayOfWeek =
                        (FIXED_DST_FORMAT == fmt) ? 1 :
                        get_day_of_week(mday, month, year);
                        dst_end_time.dayOfMonth =
                        (FIXED_DST_FORMAT == fmt) ? mday : 1;
                        dst_end_time.weekOfMonth =
                        (FIXED_DST_FORMAT == fmt) ? 1 :
                        get_week_of_month(mday, month, year);
                        /* Update flag value to indicate that a valid
                            DST end time information has been recieved*/
                        dst_data_flag = DST_VALID_END_TIME_FLAG;
                    }
                    else
                    {
                        printf("\rInvalid values! Please enter the "
                                " values in specified format\r\n");
                    }
                }
            }

            if (DST_VALID_END_TIME_FLAG == dst_data_flag)
            {
                dst_config.startDst = dst_start_time;
                dst_config.stopDst = dst_end_time;
                Cy_RTC_GetDateAndTime(&curr_date_time);
                rtc_status = Cy_RTC_EnableDstTime(&dst_config, &curr_date_time);
                if (CY_RTC_SUCCESS == rtc_status)
                {
                    dst_data_flag = DST_ENABLED_FLAG;
                    printf("\rDST time updated\r\n\n");
                }
                else
                {
                    handle_app_error();
                }
            }
        }

        else if (RTC_CMD_DISABLE_DST == dst_cmd)
        {
            dst_end_time.format = CY_RTC_DST_FIXED;
            dst_end_time.hour = 0;
            dst_end_time.month = 1;
            dst_end_time.dayOfWeek = 1;
            dst_end_time.dayOfMonth = 1;
            dst_end_time.weekOfMonth = 1;

            dst_start_time = dst_end_time;
            dst_config.startDst = dst_start_time;
            dst_config.stopDst = dst_end_time;

            Cy_RTC_GetDateAndTime(&curr_date_time);

            rtc_status = Cy_RTC_EnableDstTime(&dst_config, &curr_date_time);
            if (CY_RTC_SUCCESS == rtc_status)
            {
                dst_data_flag = DST_DISABLED_FLAG;
                printf("\rDST feature disabled\r\n\n");
            }
            else
            {
                handle_app_error();
            }
        }
        else if (RTC_CMD_QUIT_CONFIG_DST == dst_cmd)
        {
            printf("\rExit from DST Configuration \r\n\n");
        }
    }
}


/*******************************************************************************
* Function Name: rtc_init
********************************************************************************
* Summary:
*  This functions initializes the Real-Time Clock.
*
* Parameter:
*  void
*
* Return:
*  cy_en_rtc_status_t
*******************************************************************************/
cy_en_rtc_status_t rtc_init(void)
{
    /* Variable used to store return status of RTC API */
    cy_en_rtc_status_t rtc_status;
    uint32_t rtc_access_retry = RTC_ACCESS_RETRY_COUNT;

    /* RTC block doesn't allow to access, when synchronizing the user registers
    * and the internal actual RTC registers. It will return RTC_BUSY value, if
    * it is not available to update the configuration values. Needs to retry,
    * if it doesn't return CY_RTC_SUCCESS. */

    do
    {
        rtc_status = Cy_RTC_Init(&CYBSP_RTC_config);
        rtc_access_retry--;
        Cy_SysLib_Delay(RTC_RETRY_DELAY_MS);
    } while((rtc_status != CY_RTC_SUCCESS) && (rtc_access_retry != 0));

    return rtc_status;
}


/*******************************************************************************
* Function Name: print_date_time
********************************************************************************
* Summary:
*  This functions reads date and time data from RTC and prints it over UART.
*
* Parameter:
*  cy_stc_rtc_config_t*
*
* Return:
*  void
*******************************************************************************/
void print_date_time(void)
{
    uint32_t year;
    struct tm date_time;
    char buffer[STRING_BUFFER_SIZE];
    cy_stc_rtc_config_t curr_date_time;

    /* Get the current date and time */
    Cy_RTC_GetDateAndTime(&curr_date_time);

    year = RTC_CENTURY + curr_date_time.year;

    /* The number of days that precede each month of the year, 
    not including Feb 29 */
    static const uint16_t CUMULATIVE_DAYS[] =
        { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };

    date_time.tm_sec = (int32_t)curr_date_time.sec;
    date_time.tm_min = (int32_t)curr_date_time.min;
    date_time.tm_hour = (int32_t)curr_date_time.hour;
    date_time.tm_mday = (int32_t)curr_date_time.date;
    date_time.tm_mon  = (int32_t)(curr_date_time.month - 1u);
    date_time.tm_year = (int32_t)(year - TM_YEAR_BASE);
    date_time.tm_wday = (int32_t)(curr_date_time.dayOfWeek - 1u);
    date_time.tm_yday = (int32_t)CUMULATIVE_DAYS[date_time.tm_mon] + (int32_t)curr_date_time.date - 1 +
                        (((int32_t)(curr_date_time.month) >= 3 &&
                        (int32_t)(Cy_RTC_IsLeapYear((uint32_t)year) ? 1u : 0u)));
    date_time.tm_isdst = -1;

    strftime(buffer, sizeof(buffer), "%c", &date_time);
    printf("\r%s", buffer);
    memset(buffer, '\0', sizeof(buffer));
}


/*******************************************************************************
* Function Name: main
********************************************************************************
* Summary:
*   This function:
*  - Initializes the device and board peripherals
*  - Initializes RTC
*  - The loop checks for the user command and process the commands
*
* Parameters :
*  void
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t rslt;
    uint32_t cmd = 0;
    cy_en_rtc_status_t rtc_status;

    /* Initialize the device and board peripherals */
    rslt = cybsp_init();
    if (CY_RSLT_SUCCESS != rslt)
    {
        handle_app_error();
    }

    /* Initialize retarget-io middleware */
    init_retarget_io();

    /* Enable global interrupts */
    __enable_irq();

    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen */
    printf("\x1b[2J\x1b[;H");
    printf("**************** PSOC Edge MCU: RTC Basics ****************\r\n\n");

    /* Initialize RTC */
    rtc_status = rtc_init();
    if(CY_RTC_SUCCESS != rtc_status)
    {
        handle_app_error();
    }

    /* Display available commands */
    printf("Available commands \r\n");
    printf("1 : Set new time and date\r\n");
    printf("2 : Configure DST feature\r\n\n");

    /* Enable CM55. */
    /* CM55_APP_BOOT_ADDR must be updated if CM55 memory layout is changed.*/
    Cy_SysEnableCM55(MXCM55, CM55_APP_BOOT_ADDR, CM55_BOOT_WAIT_TIME_USEC);

    for (;;)
    {
        /* Print current date and time */        
        print_date_time();
        
        cmd = Cy_SCB_UART_Get(CYBSP_DEBUG_UART_HW);
        if (CY_SCB_UART_RX_NO_DATA != cmd)
        {
            if (RTC_CMD_SET_DATE_TIME == cmd)
            {
                printf("\r[Command] : Set new time\r\n");
                set_new_time(INPUT_TIMEOUT_MS);
            }
            else if (RTC_CMD_CONFIG_DST == cmd)
            {
                printf("\r[Command] : Configure DST feature\r\n");
                set_dst_feature(INPUT_TIMEOUT_MS);
            }
        }
    }
}

/* [] END OF FILE */