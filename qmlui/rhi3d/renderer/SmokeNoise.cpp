/*
  Q Light Controller Plus
  SmokeNoise.cpp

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

#include "renderer/SmokeNoise.h"

#include <QtCore/QtMath>
#include <random>
#include <vector>

namespace
{

QByteArray generate()
{
    const int size = SmokeNoise::kSmokeNoiseSize;
    std::vector<float> sum(size_t(size) * size * size, 0.0f);
    // fixed seed: the same smoke on every run. The mt19937 sequence is
    // defined by the standard, while std::uniform_real_distribution is not,
    // so convert the raw output to keep the same smoke on every platform
    std::mt19937 rng(0x51A0CE);
    auto random01 = [&rng]() -> float { return float(rng() >> 8) / 16777216.0f; };

    float amplitude = 0.55f;
    for (int octave = 0; octave < SmokeNoise::kSmokeNoiseOctaves; ++octave)
    {
        // lattice cells per tile: the tile spans kSmokeNoiseTile noise units
        // and every octave doubles the frequency. Wrapping the lattice
        // indices makes the texture tile seamlessly
        const int period = SmokeNoise::kSmokeNoiseTile << octave;
        std::vector<float> lattice(size_t(period) * period * period);
        for (float &value : lattice)
            value = random01();

        // per axis, for each texel center: the two lattice indices around it
        // (wrapped, so the texture tiles) and the smoothstep weight between them
        std::vector<int> index0(size);
        std::vector<int> index1(size);
        std::vector<float> weight(size);
        for (int i = 0; i < size; ++i)
        {
            const float u = (float(i) + 0.5f) * float(period) / float(size);
            const int cell = int(qFloor(u));
            const float f = u - float(cell);
            index0[i] = cell % period;
            index1[i] = (cell + 1) % period;
            weight[i] = f * f * (3.0f - 2.0f * f);
        }

        const size_t slice = size_t(period) * period;
        for (int z = 0; z < size; ++z)
        {
            const float *z0 = &lattice[index0[z] * slice];
            const float *z1 = &lattice[index1[z] * slice];
            const float wz = weight[z];
            for (int y = 0; y < size; ++y)
            {
                const float *z0y0 = z0 + size_t(index0[y]) * period;
                const float *z0y1 = z0 + size_t(index1[y]) * period;
                const float *z1y0 = z1 + size_t(index0[y]) * period;
                const float *z1y1 = z1 + size_t(index1[y]) * period;
                const float wy = weight[y];
                float *row = &sum[(size_t(z) * size + y) * size];
                for (int x = 0; x < size; ++x)
                {
                    const int x0 = index0[x];
                    const int x1 = index1[x];
                    const float wx = weight[x];
                    const float nx00 = z0y0[x0] + (z0y0[x1] - z0y0[x0]) * wx;
                    const float nx10 = z0y1[x0] + (z0y1[x1] - z0y1[x0]) * wx;
                    const float nx01 = z1y0[x0] + (z1y0[x1] - z1y0[x0]) * wx;
                    const float nx11 = z1y1[x0] + (z1y1[x1] - z1y1[x0]) * wx;
                    const float nxy0 = nx00 + (nx10 - nx00) * wy;
                    const float nxy1 = nx01 + (nx11 - nx01) * wy;
                    row[x] += amplitude * (nxy0 + (nxy1 - nxy0) * wz);
                }
            }
        }
        amplitude *= 0.55f;
    }

    QByteArray texels(int(sum.size()), Qt::Uninitialized);
    uchar *out = reinterpret_cast<uchar *>(texels.data());
    for (size_t i = 0; i < sum.size(); ++i)
    {
        const float v = qBound(0.0f, sum[i] / SmokeNoise::kSmokeNoiseAmplitude, 1.0f);
        out[i] = uchar(qRound(v * 255.0f));
    }
    return texels;
}

} // namespace

const QByteArray &SmokeNoise::data()
{
    static const QByteArray texels = generate();
    return texels;
}
