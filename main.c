#include "liquidcrystal_i2c.h"
#include <stdio.h>

#define SET_BLINK_SETTITNG     11U
#define ORDER_BLINK_SETTITNG   3U
#define NOT_TURN_OFF_LIGHT     24

typedef enum
{
    FALSE = 0,
    TRUE = 1
} Boolean;

typedef enum
{
    SETTING = 	0U,
    UP        	,
    DOWN      	,
    SHOW_SETTING,
    NOT_PRESS
} ButonStatusType;

typedef enum
{
    TIME_HOURS     	=  0U,
    TIME_MINUTES   	,
    TIME_SECONDS   	,
    ALARM_HOURS     	,
    ALARM_MINUTES   	,
    ALARM_SECONDS   	,
    ALARM_STATUS,
    ALARM_TIME,
    LCD_STARTLIGHT,
    LCD_STOPLIGHT,
    NOT_BLINK
} SetBlinkType;

typedef enum
{
    LINE_LCD_0     	=  0U,
    LINE_LCD_1     	,
    LINE_LCD_NONE
} LineLCDType;

typedef enum
{
    ALL_LINES_LCD_0     	=  0U,
    ALL_LINES_LCD_1     	,
    ALL_LINES_LCD_2
} AllLinesLCDType;

typedef struct
{
    uint8_t Time_Hours;
    uint8_t Time_Minutes;
    uint8_t Time_Seconds;
    uint8_t Alarm_Hours;
    uint8_t Alarm_Minutes;
    uint8_t Alarm_Seconds;
    uint8_t Alarm_Status;
    uint8_t Alarm_Time;      /* Minutes */
    uint8_t StartOffLight;  /* Hours */
    uint8_t StopOffLight;   /* Hours */
} TimeAndAlarmType;

void RTC_Configuration(void);
void NVIC_Configuration(void);
void RTC_IRQHandler(void);
void I2C_LCD_Configuration(void);
void ShowInforScreen(TimeAndAlarmType *TimeAlarm, uint8_t *TempSetBlink);
ButonStatusType GetButon(void);
void RTC_Setup(void);
void UpdateTimeAndAlarm(void);
void GPIO_Config(void);
void PressSettingButton(TimeAndAlarmType *TmAndAl);
void SettingUpDownShowMode(TimeAndAlarmType *TmAndAl);
void ShowMode(void);
void CheckSetting(void);
void ShowStatusAndTimeAlarm(void);
void HandleAlarm(void);
void TurnOffONBacklight(void);
void ShowTimeTurnOffOnBacklight(void);
void ShowTimeAndAlarm(TimeAndAlarmType *TimeAlarm);

static TimeAndAlarmType TimeAndAlarm;
static TimeAndAlarmType TimeAndAlarmSetting;
static ButonStatusType ButonStatus = NOT_PRESS;
static uint8_t SetBlink[SET_BLINK_SETTITNG][ORDER_BLINK_SETTITNG] =
{
    {TIME_HOURS,   	   LINE_LCD_0,              8U},
    {TIME_MINUTES, 	   LINE_LCD_0,             11U},
    {TIME_SECONDS, 	   LINE_LCD_0,             14U},
    {ALARM_HOURS,   	 LINE_LCD_1,              8U},
    {ALARM_MINUTES, 	 LINE_LCD_1,             11U},
    {ALARM_SECONDS, 	 LINE_LCD_1,             14U},
    {ALARM_STATUS, 	   LINE_LCD_0,             13U},
    {ALARM_TIME, 	     LINE_LCD_1,             11U},
    {LCD_STARTLIGHT, 	 LINE_LCD_1,              2U},
    {LCD_STOPLIGHT, 	 LINE_LCD_1,             13U},
    {NOT_BLINK,        LINE_LCD_NONE, LINE_LCD_NONE}
};
static int8_t *PointerToSetting;
static int8_t SettingCount = -1;
static AllLinesLCDType AllLinesLCD = ALL_LINES_LCD_0;
static Boolean AlarmStatus = FALSE;
static Boolean TurnOffLight = TRUE;

int main(void)
{

    static TimeAndAlarmType TempTimeAndAlarmSetting;

    GPIO_Config();
    I2C_LCD_Configuration();
    HD44780_Init(2);
    HD44780_Clear();

    NVIC_Configuration();
    RTC_Configuration();

    TimeAndAlarmSetting.Alarm_Time = 1U;  /* 1 Min*/
    /* Default is enabled */
    TimeAndAlarmSetting.Alarm_Status = FALSE;

    /* Default to enable light */
    TimeAndAlarmSetting.StartOffLight = NOT_TURN_OFF_LIGHT;
    TimeAndAlarmSetting.StopOffLight = NOT_TURN_OFF_LIGHT;
    while (1)
    {

        PressSettingButton(&TempTimeAndAlarmSetting);
        if (ButonStatus == SETTING)
        {
            SettingUpDownShowMode(&TempTimeAndAlarmSetting);
        }
        else
        {
            ShowMode();
        }
        /* Handle Alarm */
        HandleAlarm();
        TurnOffONBacklight();
    }
}
void TurnOffONBacklight(void)
{
    if ((TimeAndAlarmSetting.StartOffLight != NOT_TURN_OFF_LIGHT) && (TimeAndAlarmSetting.StartOffLight <= TimeAndAlarm.Time_Hours ) \
            && (TimeAndAlarmSetting.StopOffLight >= TimeAndAlarm.Time_Hours) && ((TimeAndAlarmSetting.StopOffLight != NOT_TURN_OFF_LIGHT))
       )
    {
        if (TurnOffLight == TRUE)
        {
            HD44780_NoBacklight();
            TurnOffLight = FALSE;
        }
    }
    else
    {
        HD44780_Backlight();
        TurnOffLight = TRUE;
    }

}
void HandleAlarm (void)
{
    static uint8_t u8Alarm_Minutes = 0;

    if (TimeAndAlarmSetting.Alarm_Status == TRUE)
    {
        if ((TimeAndAlarmSetting.Alarm_Hours == TimeAndAlarm.Time_Hours) && (TimeAndAlarmSetting.Alarm_Minutes == TimeAndAlarm.Time_Minutes) \
                && (TimeAndAlarmSetting.Alarm_Seconds == TimeAndAlarm.Time_Seconds) && (AlarmStatus == FALSE)
           )
        {
            GPIO_SetBits(GPIOC, GPIO_Pin_13);

            u8Alarm_Minutes = TimeAndAlarmSetting.Alarm_Minutes + TimeAndAlarmSetting.Alarm_Time;
            /**
            Alarm_Minutes = 20min
            Alarm_Time = 50min
            -> Hours will be nexted and mins = 50 (Alarm_Time) - (60 - 20(Alarm_Minutes)) = 10
            Alarm_Minutes = 59min
            Alarm_Time = 2min
            -> Hours will be nexted and mins = 59 (Alarm_Time) - (60 - 2(Alarm_Minutes)) = 1
            */
            if (u8Alarm_Minutes > 59)
            {
                TimeAndAlarmSetting.Alarm_Hours++;
                if (TimeAndAlarmSetting.Alarm_Hours > 23U)
                {
                    TimeAndAlarmSetting.Alarm_Hours = 0;
                }
                u8Alarm_Minutes= TimeAndAlarmSetting.Alarm_Time - (60 - TimeAndAlarm.Alarm_Minutes);
            }
            /* Alarm is enabled */
            AlarmStatus = TRUE;
        }

        if (	AlarmStatus == TRUE)
        {
            if ((TimeAndAlarmSetting.Alarm_Hours == TimeAndAlarm.Time_Hours) && (u8Alarm_Minutes == TimeAndAlarm.Time_Minutes) \
                    && (TimeAndAlarmSetting.Alarm_Seconds == TimeAndAlarm.Time_Seconds)
               )
            {
                GPIO_ResetBits(GPIOC, GPIO_Pin_13);
                AlarmStatus = FALSE;
            }

            if (NOT_PRESS != GetButon())
            {
                GPIO_ResetBits(GPIOC, GPIO_Pin_13);
                AlarmStatus = FALSE;
            }
        }

    }
}
void ShowMode(void)
{
    if (SHOW_SETTING == GetButon())
    {
        HD44780_Clear();
        AllLinesLCD++;
    }

    if (AllLinesLCD == ALL_LINES_LCD_0)
    {
        ShowInforScreen(&TimeAndAlarm, &SetBlink[SET_BLINK_SETTITNG - 1U][0]);
    }
    else if (AllLinesLCD == ALL_LINES_LCD_1)
    {
        ShowStatusAndTimeAlarm();
    }
    else if (AllLinesLCD == ALL_LINES_LCD_2)
    {
        ShowTimeTurnOffOnBacklight();
    }
    else
    {
        AllLinesLCD = ALL_LINES_LCD_0;
    }
}
void ShowTimeTurnOffOnBacklight(void)
{
    char Str[16];

    HD44780_SetCursor(0,0);
    HD44780_PrintStr("Time Off Light");
    HD44780_SetCursor(1,1);

    if (TimeAndAlarmSetting.StartOffLight == NOT_TURN_OFF_LIGHT)
    {
        HD44780_PrintStr("--H");
    }
    else
    {
        sprintf(&Str[0], "%0.2dH", TimeAndAlarmSetting.StartOffLight);
        HD44780_PrintStr(&Str[0]);
    }
    HD44780_SetCursor(6,1);
    HD44780_PrintStr("==>");
    HD44780_SetCursor(12,1);
    if (TimeAndAlarmSetting.StopOffLight == NOT_TURN_OFF_LIGHT)
    {
        HD44780_PrintStr("--H");
    }
    else
    {
        sprintf(&Str[0], "%0.2dH", TimeAndAlarmSetting.StopOffLight);
        HD44780_PrintStr(&Str[0]);
    }
}
void ShowStatusAndTimeAlarm(void)
{
    char Str[16];

    HD44780_SetCursor(0,0);
    HD44780_PrintStr("Alm Status: ");
    HD44780_SetCursor(0,1);
    HD44780_PrintStr("Alm Time: ");

    if (TimeAndAlarmSetting.Alarm_Status == FALSE)
    {
        HD44780_SetCursor(12,0);
        HD44780_PrintStr("OFF");
    }
    else
    {
        HD44780_SetCursor(12,0);
        HD44780_PrintStr("ON ");
    }

    HD44780_SetCursor(10,1);
    sprintf(&Str[0], "%0.2d", TimeAndAlarmSetting.Alarm_Time);
    HD44780_PrintStr(&Str[0]);
    HD44780_SetCursor(13,1);
    HD44780_PrintStr("Min");
}
void CheckSetting(void)
{
    static int8_t StartLight = 0;

    if ((SetBlink[SettingCount][0] == TIME_HOURS) || (SetBlink[SettingCount][0] == ALARM_HOURS))
    {
        if (*PointerToSetting > 23)
        {
            *PointerToSetting = 0U;
        }
        if (*PointerToSetting < 0)
        {
            *PointerToSetting = 23U;
        }
    }
    else if ((SetBlink[SettingCount][0] == TIME_MINUTES) || (SetBlink[SettingCount][0] == TIME_SECONDS) || (SetBlink[SettingCount][0] == ALARM_MINUTES) || (SetBlink[SettingCount][0] == ALARM_SECONDS))
    {
        if (*PointerToSetting > 59)
        {
            *PointerToSetting = 0U;
        }
        if (*PointerToSetting < 0)
        {
            *PointerToSetting = 59U;
        }
    }
    else if (SetBlink[SettingCount][0] == ALARM_TIME)
    {
        if (*PointerToSetting > 59)
        {
            *PointerToSetting = 60U;
        }
        if (*PointerToSetting == 0U)
        {
            *PointerToSetting = 1U;
        }
    }
    else if (SetBlink[SettingCount][0] == ALARM_STATUS)
    {
        if ((*PointerToSetting % 2) == 0U)
        {
            TimeAndAlarmSetting.Alarm_Status = FALSE;
        }
        else
        {
            TimeAndAlarmSetting.Alarm_Status = TRUE;
        }
    }
    else if (SetBlink[SettingCount][0] == LCD_STARTLIGHT)
    {
        if (*PointerToSetting > NOT_TURN_OFF_LIGHT)
        {
            *PointerToSetting = 0U;
        }
        if (*PointerToSetting < 0)
        {
            *PointerToSetting = NOT_TURN_OFF_LIGHT;
        }

        StartLight = *PointerToSetting;
        TimeAndAlarmSetting.StopOffLight = (uint8_t)StartLight;
    }
    else if(SetBlink[SettingCount][0] == LCD_STOPLIGHT)
    {
        if (*PointerToSetting > NOT_TURN_OFF_LIGHT)
        {
            *PointerToSetting = 0U;
        }
        if (*PointerToSetting < StartLight)
        {
            *PointerToSetting = StartLight;
        }
    }
    else
    {
        /* Do nothing */
    }
}
void SettingUpDownShowMode(TimeAndAlarmType *TmAndAl)
{
    if (UP == GetButon())
    {
        *PointerToSetting += 1U;
        CheckSetting();
        ShowInforScreen(&TimeAndAlarmSetting, &SetBlink[SettingCount][0]);
    }
    if (DOWN == GetButon())
    {
        *PointerToSetting -= 1U;
        CheckSetting();
        ShowInforScreen(&TimeAndAlarmSetting, &SetBlink[SettingCount][0]);
    }

    if (SHOW_SETTING == GetButon())
    {
        HD44780_Clear();
        SettingCount = -1;
        ButonStatus = NOT_PRESS;
        /* Update Time */
        if ((TmAndAl->Time_Hours != TimeAndAlarmSetting.Time_Hours) || (TmAndAl->Time_Minutes != TimeAndAlarmSetting.Time_Minutes) || \
                (TmAndAl->Time_Seconds != TimeAndAlarmSetting.Time_Seconds)
           )
        {
            UpdateTimeAndAlarm();
        }
        /* Update Alarm */
        TimeAndAlarm.Alarm_Hours = TimeAndAlarmSetting.Alarm_Hours ;
        TimeAndAlarm.Alarm_Minutes = TimeAndAlarmSetting.Alarm_Minutes;
        TimeAndAlarm.Alarm_Seconds = TimeAndAlarmSetting.Alarm_Seconds ;
        HD44780_NoBlink();
    }
}
void PressSettingButton(TimeAndAlarmType *TmAndAl)
{
    if (SETTING == GetButon())
    {
        /* Next will show Time and Alarm */
        AllLinesLCD = ALL_LINES_LCD_0;

        if (SettingCount == -1)
        {
            ButonStatus = SETTING;
            TimeAndAlarmSetting.Time_Hours   = TimeAndAlarm.Time_Hours;
            TimeAndAlarmSetting.Time_Minutes = TimeAndAlarm.Time_Minutes;
            TimeAndAlarmSetting.Time_Seconds = TimeAndAlarm.Time_Seconds;

            TmAndAl->Time_Hours   = TimeAndAlarmSetting.Time_Hours;
            TmAndAl->Time_Minutes = TimeAndAlarmSetting.Time_Minutes;
            TmAndAl->Time_Seconds = TimeAndAlarmSetting.Time_Seconds;

            PointerToSetting = (int8_t *)&TimeAndAlarmSetting - 1U;
        }
        HD44780_Clear();
        SettingCount++;
        PointerToSetting = PointerToSetting + 1U ;

        ShowInforScreen(&TimeAndAlarmSetting, &SetBlink[SettingCount][0]);

        if (SetBlink[SettingCount][0] == NOT_BLINK)
        {
            SettingCount = -1;
            ButonStatus = NOT_PRESS;
            /* Update Time */
            if ((TmAndAl->Time_Hours != TimeAndAlarmSetting.Time_Hours) || (TmAndAl->Time_Minutes != TimeAndAlarmSetting.Time_Minutes) || \
                    (TmAndAl->Time_Seconds != TimeAndAlarmSetting.Time_Seconds)
               )
            {
                UpdateTimeAndAlarm();
            }
            /* Update Alarm */
            TimeAndAlarm.Alarm_Hours   = TimeAndAlarmSetting.Alarm_Hours ;
            TimeAndAlarm.Alarm_Minutes = TimeAndAlarmSetting.Alarm_Minutes;
            TimeAndAlarm.Alarm_Seconds = TimeAndAlarmSetting.Alarm_Seconds ;

            HD44780_NoBlink();
        }
    }

}
void UpdateTimeAndAlarm(void)
{
    RTC_Setup();
    RTC_SetCounter((TimeAndAlarmSetting.Time_Hours*3600 + TimeAndAlarmSetting.Time_Minutes*60 + TimeAndAlarmSetting.Time_Seconds));
    BKP_WriteBackupRegister(BKP_DR1, 0xA5A5);
}
ButonStatusType GetButon(void)
{
    ButonStatusType  Buton = NOT_PRESS;

    if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_11) == 0U)
    {
        Delay_Ms(50);
        if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_11) == 0U)
        {
            Buton = SETTING;
        }
    }
    else if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_10) == 0U)
    {
        Delay_Ms(50);
        if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_10) == 0U)
        {
            Buton = UP;
        }
    }
    else if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1) == 0U)
    {
        Delay_Ms(50);
        if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1) == 0U)
        {
            Buton = DOWN;
        }
    }
    else if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0) == 0U)
    {
        Delay_Ms(50);
        if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0) == 0U)
        {
            Buton = SHOW_SETTING;
        }
    }
    else
    {
        Buton = NOT_PRESS;
    }

    return Buton;
}
void ShowInforScreen(TimeAndAlarmType *TimeAlarm, uint8_t *TempSetBlink)
{
    if ((*TempSetBlink == ALARM_STATUS) || (*TempSetBlink == ALARM_TIME))
    {
        ShowStatusAndTimeAlarm();
    }
    else if ((*TempSetBlink == LCD_STARTLIGHT) || (*TempSetBlink == LCD_STOPLIGHT))
    {
        ShowTimeTurnOffOnBacklight();
    }
    else
    {
        ShowTimeAndAlarm(TimeAlarm);
    }
    if (*TempSetBlink != NOT_BLINK)
    {
        HD44780_SetCursor(*(TempSetBlink + 2), *(TempSetBlink + 1));
        HD44780_Blink();
    }
}
void ShowTimeAndAlarm(TimeAndAlarmType *TimeAlarm)
{
    char Str[16];
        
    /************************************ Show Time ***********************************/
    HD44780_SetCursor(0,0);
    HD44780_PrintStr("Time  ");
    HD44780_SetCursor(7,0);
    sprintf(&Str[0], "%0.2d:", TimeAlarm->Time_Hours);
    HD44780_PrintStr(&Str[0]);
    HD44780_SetCursor(10,0);
    sprintf(&Str[0], "%0.2d:", TimeAlarm->Time_Minutes);
    HD44780_PrintStr(&Str[0]);
    HD44780_SetCursor(13,0);
    sprintf(&Str[0], "%0.2d", TimeAlarm->Time_Seconds);
    HD44780_PrintStr(&Str[0]);

    /************************************ Show Alarm  ***********************************/
    HD44780_SetCursor(0,1);
    HD44780_PrintStr("Alarm ");
    HD44780_SetCursor(7,1);
    sprintf(&Str[0], "%0.2d:", TimeAlarm->Alarm_Hours);
    HD44780_PrintStr(&Str[0]);
    HD44780_SetCursor(10,1);
    sprintf(&Str[0], "%0.2d:", TimeAlarm->Alarm_Minutes);
    HD44780_PrintStr(&Str[0]);
    HD44780_SetCursor(13,1);
    sprintf(&Str[0], "%0.2d", TimeAlarm->Alarm_Seconds);
    HD44780_PrintStr(&Str[0]);
}
void NVIC_Configuration(void)
{
    NVIC_InitTypeDef NVIC_InitStructure;

    /* Config Priority interrupt */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    /* Enable Interrupt for RTC */
    NVIC_InitStructure.NVIC_IRQChannel = RTC_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}
void RTC_Configuration(void)
{
    /* Check RTC already configured or not by checking backup data register */
    if (BKP_ReadBackupRegister(BKP_DR1) != 0xA5A5)
    {
        RTC_Setup();
        BKP_WriteBackupRegister(BKP_DR1, 0xA5A5);
    }
    else
    {
        RTC_WaitForSynchro();
        RTC_ITConfig(RTC_IT_SEC, ENABLE);
        RTC_WaitForLastTask();
        RCC_ClearFlag();
    }

}
void RTC_Setup(void)
{
    /* Enable clock for PWR va BKP */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR | RCC_APB1Periph_BKP, ENABLE);
    PWR_BackupAccessCmd(ENABLE);
    BKP_DeInit();
    RCC_LSEConfig(RCC_LSE_ON);
    while (RCC_GetFlagStatus(RCC_FLAG_LSERDY) == RESET)
    {}
    RCC_RTCCLKConfig(RCC_RTCCLKSource_LSE);
    RCC_RTCCLKCmd(ENABLE);
    RTC_WaitForSynchro();
    RTC_WaitForLastTask();
    RTC_ITConfig(RTC_IT_SEC, ENABLE);
    RTC_WaitForLastTask();
    RTC_SetPrescaler(32767); /* RTC period = RTCCLK/RTC_PR = (32.768 KHz)/(32767+1) */
    RTC_WaitForLastTask();

    RTC_SetCounter(0);
    RTC_WaitForLastTask();
}
void RTC_IRQHandler(void)
{
    uint32_t TimeVar = 0;

    if (RTC_GetITStatus(RTC_IT_SEC) != RESET)
    {
        /* Clear the RTC Second interrupt */
        RTC_ClearITPendingBit(RTC_IT_SEC);
        /* Wait until last write operation on RTC registers has finished */
        RTC_WaitForLastTask();

        TimeVar = RTC_GetCounter();
			  /* when it was over
        0x0001517F = 23H*3600 + 59M*60 + 59S
			  */
				TimeVar = TimeVar%86400;
			
        /* Caclute time */
        TimeAndAlarm.Time_Hours = (uint8_t)(TimeVar / 3600);
        TimeAndAlarm.Time_Minutes = (TimeVar % 3600) / 60;
        TimeAndAlarm.Time_Seconds = (TimeVar % 3600) % 60;
    }
}
void I2C_LCD_Configuration(void)
{
    GPIO_InitTypeDef  GPIO_InitStructure;
    I2C_InitTypeDef  I2C_InitStructure;

    /* PortB clock enable */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    /* I2C1 clock enable */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE);
    GPIO_StructInit(&GPIO_InitStructure);

    /* SCL (PB6) */
    /* SDA (PB7) */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_OD;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* Configure I2Cx */
    I2C_StructInit(&I2C_InitStructure);
    I2C_InitStructure.I2C_Mode = I2C_Mode_I2C;
    I2C_InitStructure.I2C_DutyCycle = I2C_DutyCycle_2;
    I2C_InitStructure.I2C_OwnAddress1 = 0x00;
    I2C_InitStructure.I2C_Ack = I2C_Ack_Enable;
    I2C_InitStructure.I2C_AcknowledgedAddress = I2C_AcknowledgedAddress_7bit;
    I2C_InitStructure.I2C_ClockSpeed = 100000;

    I2C_Init(I2C_Chanel, &I2C_InitStructure);
    I2C_Cmd(I2C_Chanel, ENABLE);
}
void GPIO_Config(void)
{
    GPIO_InitTypeDef  GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB|RCC_APB2Periph_GPIOC, ENABLE);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10|GPIO_Pin_11|GPIO_Pin_0|GPIO_Pin_1;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    /* Turn Off */
    GPIO_ResetBits(GPIOC, GPIO_Pin_13);
}
