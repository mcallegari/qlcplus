/*
  Q Light Controller Plus
  PassVolumetric.h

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

#include <QtCore/QSize>
#include <QtGui/QVector3D>
#include <rhi/qrhi.h>

#include "core/RenderGraph.h"

class RhiScene;

/*
 * Light scattered by the smoke volume from emissive patches (pixel bars,
 * LED walls, videos) and from rect area lights.
 *
 * The light of the patches is computed in a world-space grid over the smoke
 * volume (light volume), only when the patches or the volume change, so the
 * cost of the smoke does not depend on how many emitters there are.
 * The smoke is ray-marched at half resolution, reading the light volume and
 * evaluating the area lights, then added to the lighting target with a
 * depth-aware upsample. Runs after PassLighting.
 */
class PassVolumetric final : public RenderPass
{
public:
    void prepare(FrameContext &ctx) override;
    void execute(FrameContext &ctx) override;

private:
    bool ensureResources(FrameContext &ctx);
    void releaseResources();
    bool ensureLightVolume(FrameContext &ctx);
    void releaseLightVolume();
    bool ensureMarchBindings(FrameContext &ctx);

    // march and composite
    QRhiTexture *m_volumeTex = nullptr;
    QRhiTextureRenderTarget *m_volumeRt = nullptr;
    QRhiRenderPassDescriptor *m_volumeRpDesc = nullptr;
    QRhiTextureRenderTarget *m_compositeRt = nullptr;
    QRhiRenderPassDescriptor *m_compositeRpDesc = nullptr;
    QRhiBuffer *m_ubo = nullptr;
    QRhiSampler *m_pointSampler = nullptr;
    QRhiSampler *m_noiseSampler = nullptr;
    QRhiSampler *m_gridSampler = nullptr;
    QRhiShaderResourceBindings *m_marchSrb = nullptr;
    QRhiShaderResourceBindings *m_compositeSrb = nullptr;
    QRhiGraphicsPipeline *m_marchPipeline = nullptr;
    QRhiGraphicsPipeline *m_compositePipeline = nullptr;
    // the 3D texture bound to the march as light volume: the grid, or a placeholder
    QRhiTexture *m_marchGridTex = nullptr;

    // what the resources were built for
    QRhiTexture *m_lightingColor = nullptr;
    QRhiTexture *m_gbufDepth = nullptr;
    QRhiTexture *m_gbufPos = nullptr;
    QRhiTexture *m_noiseMap = nullptr;
    QSize m_size;
    bool m_gbufWorldPos = false;

    // light volume
    QRhiTexture *m_gridTex = nullptr;
    QRhiBuffer *m_patchBuffer = nullptr;
    QRhiBuffer *m_gridUbo = nullptr;
    QRhiShaderResourceBindings *m_gridSrb = nullptr;
    QRhiComputePipeline *m_gridPipeline = nullptr;
    QVector3D m_gridMin;
    QVector3D m_gridMax;
    int m_gridDims[3] = { 0, 0, 0 };
    quint64 m_gridRevision = 0;
    bool m_gridDirty = true;   // to compute before the next march
    bool m_gridReady = false;  // holds the light of the current patches
    bool m_gridUnsupported = false;

    bool m_active = false;
    bool m_useGrid = false;
};
