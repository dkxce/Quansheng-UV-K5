/* Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

#ifdef ENABLE_PWRON_PASSWORD

#include <string.h>

#include "ARMCM0.h"
#include "app/uart.h"
#include "audio.h"
#include "driver/keyboard.h"
#include "driver/st7565.h"
#include "misc.h"
#include "settings.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/lock.h"

static void Render(void)
{
	unsigned int i;
	char         String[9];

	memset(gStatusLine,  0, sizeof(gStatusLine));
	UI_DisplayClear();

	UI_PrintString("LOCK", 0, 127, 1, 10);
	for (i = 0; i < sizeof(gInputBox); i++)
		String[i] = (gInputBox[i] == 10) ? '-' : '*';
	String[sizeof(gInputBox)] = 0;
	UI_PrintString(String, 0, 127, 3, 12);

	ST7565_BlitStatusLine();
	ST7565_BlitFullScreen();
}

void UI_DisplayLock(void)
{
	KEY_Code_t  Key;
	bool        bAccepted;

	gUpdateDisplay = true;

	memset(gInputBox, 10, sizeof(gInputBox));
	gInputBoxIndex = 0;

	while (1)
	{
		while (!gNextTimeslice) {}

		// TODO: Original code doesn't do the below, but is needed for proper key debounce

		gNextTimeslice = false;

		bAccepted = false;

		Key = KEYBOARD_Poll();

		if (gKeyReading0 == Key)
		{
			if (++gDebounceCounter == key_debounce_10ms)
			{
				if (Key == KEY_INVALID)
				{
					gKeyReading1 = KEY_INVALID;
				}
				else
				{
					gKeyReading1 = Key;

					switch (Key)
					{
						case KEY_0:
						case KEY_1:
						case KEY_2:
						case KEY_3:
						case KEY_4:
						case KEY_5:
						case KEY_6:
						case KEY_7:
						case KEY_8:
						case KEY_9:
							/* allow entering up to 8 digits regardless of the
							   actual password length */
							INPUTBOX_Append(Key - KEY_0);
							AUDIO_PlayBeep(BEEP_1KHZ_60MS_OPTIONAL);
							gUpdateDisplay = true;
							break;

						case KEY_MENU:
							/* check the password only when M/Menu (OK) is pressed */
							{
								uint32_t Password;

								Password = StrToUL(INPUTBOX_GetAscii());

								if ((gEeprom.POWER_ON_PASSWORD) == Password)
								{
									bAccepted = true;
									AUDIO_PlayBeep(BEEP_1KHZ_60MS_OPTIONAL);
								}
								else
								{
									memset(gInputBox, 10, sizeof(gInputBox));
									gInputBoxIndex = 0;
									AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
									gUpdateDisplay = true;
								}
							}
							break;

						case KEY_EXIT:
							if (gInputBoxIndex > 0)
							{
								gInputBox[--gInputBoxIndex] = 10;
								gUpdateDisplay = true;
							}

							AUDIO_PlayBeep(BEEP_1KHZ_60MS_OPTIONAL);
							break;

						default:
							break;
					}
				}

				gKeyBeingHeld = false;
			}
		}
		else
		{
			gDebounceCounter = 0;
			gKeyReading0     = Key;
		}

#ifdef ENABLE_UART
		if (UART_IsCommandAvailable())
		{
			__disable_irq();
			UART_HandleCommand();
			__enable_irq();
		}
#endif
		if (gUpdateDisplay)
		{
			Render();
			gUpdateDisplay = false;
		}

		if (bAccepted)
		{
			/* The unlocking MENU key press must not be passed on to the
			   application (it would immediately open the menu). Wait until
			   the key is released and keep the key state cleared so the
			   app layer never sees this press. */
			gKeyReading0     = KEY_INVALID;
			gKeyReading1     = KEY_INVALID;
			gDebounceCounter = 0;

			while (KEYBOARD_Poll() != KEY_INVALID)
				;

			gKeyReading0     = KEY_INVALID;
			gKeyReading1     = KEY_INVALID;
			gDebounceCounter = 0;

			gInputBoxIndex   = 0;
			memset(gInputBox, 10, sizeof(gInputBox));

			return;
		}
	}
}

#endif