/*
  Q Light Controller Plus
  SmokeNoise.h

  Copyright (c) Massimo Callegari

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#pragma once

#include <QtCore/QByteArray>

/** Smoke density noise, baked once in a tileable 3D texture so the
 *  ray-marching shaders sample it instead of computing it per sample.
 *
 *  It is a fractal sum of value noise octaves, each one with twice the
 *  frequency and 0.55 times the amplitude of the previous one.
 *  The first octave has one lattice cell per noise unit, and a texture
 *  tile spans kSmokeNoiseTile noise units, so shaders sample it at
 *  p / kSmokeNoiseTile with repeat addressing.
 *
 *  Keep kSmokeNoiseTile and kSmokeNoiseAmplitude in sync with
 *  SMOKE_NOISE_TILE and SMOKE_NOISE_AMP in the lighting shaders. */
namespace SmokeNoise
{
/** Texels per side of the cubic texture */
constexpr int kSmokeNoiseSize = 128;
/** Noise units spanned by one texture tile */
constexpr int kSmokeNoiseTile = 8;
/** Number of octaves. The last one has 2 texels per lattice cell */
constexpr int kSmokeNoiseOctaves = 4;
/** Sum of the octave amplitudes. Texels store the noise divided by it */
constexpr float kSmokeNoiseAmplitude = 0.55f + 0.3025f + 0.166375f + 0.09150625f;

/** Returns kSmokeNoiseSize^3 bytes (R8 texels), x fastest, then y, then z.
 *  The data is generated on the first call and reused afterwards */
const QByteArray &data();
}
