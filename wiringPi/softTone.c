/*
 * softTone.c:
 *	For that authentic retro sound...
 *	Er... A little experiment to produce tones out of a Pi using
 *	one (or 2) GPIO pins and a piezeo "speaker" element.
 *	(Or a high impedance speaker, but don'y blame me if you blow-up
 *	the GPIO pins!)
 *	Copyright (c) 2012 Gordon Henderson
 ***********************************************************************
 * This file is part of wiringPi:
 *	https://projects.drogon.net/raspberry-pi/wiringpi/
 *
 *    wiringPi is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU Lesser General Public License as
 *    published by the Free Software Foundation, either version 3 of the
 *    License, or (at your option) any later version.
 *
 *    wiringPi is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU Lesser General Public License for more details.
 *
 *    You should have received a copy of the GNU Lesser General Public
 *    License along with wiringPi.
 *    If not, see <http://www.gnu.org/licenses/>.
 ***********************************************************************
 */

#include "softTone.h"
extern int _wiringPiWaveCreate(int pin, int kind, int value, int period);
extern void _wiringPiWaveWrite(int pin, int kind, int value);
extern void _wiringPiWaveStop(int pin, int kind);

int softToneCreate(int pin)
{
  return _wiringPiWaveCreate(pin, 2, 0, 5000);
}

void softToneWrite(int pin, int frequency)
{
  _wiringPiWaveWrite(pin, 2, frequency);
}

void softToneStop(int pin)
{
  _wiringPiWaveStop(pin, 2);
}
