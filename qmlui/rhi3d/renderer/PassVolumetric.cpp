/*
  Q Light Controller Plus
  PassVolumetric.cpp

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

#include "renderer/PassVolumetric.h"

#include <QtCore/QDebug>
#include <QtGui/QMatrix4x4>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/RhiContext.h"
#include "core/RenderTargetCache.h"
#include "core/ShaderManager.h"
#include "scene/Scene.h"

namespace {

// must match MAX_VOLUME_LIGHTS in volumetric_area.frag
constexpr int kMaxVolumeLights = 32;
// brightness of the light scattered by the smoke
constexpr float kAreaScattering = 1.0f;

// light volume: most patches, most cells, smallest cell size (meters)
constexpr int kMaxPatches = 2048;
constexpr int kMaxGridCells = 128 * 1024;
constexpr int kMaxGridSide = 128;
constexpr float kMinGridCell = 0.08f;
// distance where the light of a patch fades out, in meters
constexpr float kPatchLightRange = 10.0f;
// must match local_size in light_volume.comp
constexpr int kGridGroupSize = 4;

// std140 layout of VolumeUbo in volumetric_area.frag
struct VolumeUniforms
{
    float invViewProj[16];
    QVector4D cameraPos;
    QVector4D depthParams;
    QVector4D flip;
    QVector4D sizes;
    QVector4D smoke;
    QVector4D smokeVolMin;
    QVector4D smokeVolMax;
    QVector4D gridMin;
    QVector4D gridMax;
    QVector4D lightPosRange[kMaxVolumeLights];
    QVector4D lightColorIntensity[kMaxVolumeLights];
    QVector4D lightDirWidth[kMaxVolumeLights];
    QVector4D lightRightHeight[kMaxVolumeLights];
};

// GridParams in light_volume.comp
struct GridUniforms
{
    QVector4D gridMin;
    QVector4D gridMax;
    QVector4D dims;
};

// Patch in light_volume.comp
struct PatchGpu
{
    QVector4D centerWidth;
    QVector4D normalHeight;
    QVector4D right;
    QVector4D radiance;
};

bool scatteringLight(const Light &light)
{
    return light.type == Light::Type::Area
            && light.intensity > 0.0f
            && !light.color.isNull()
            && light.range > 0.0f;
}

} // namespace

void PassVolumetric::prepare(FrameContext &ctx)
{
    m_active = false;
    m_useGrid = false;
    if (!ctx.rhi || !ctx.targets || !ctx.shaders || !ctx.scene || !ctx.lightingEnabled)
        return;
    if (!ctx.scene->volumetricEnabled() || ctx.scene->smokeAmount() <= 0.0f)
        return;
    bool hasLights = false;
    for (const Light &light : ctx.scene->lights())
    {
        if (scatteringLight(light))
        {
            hasLights = true;
            break;
        }
    }
    const bool hasPatches = !ctx.scene->emissivePatches().isEmpty();
    if (!hasLights && !hasPatches)
        return;
    if (!ensureResources(ctx))
        return;
    m_useGrid = hasPatches && ensureLightVolume(ctx);
    if (!hasLights && !m_useGrid)
        return;
    m_active = ensureMarchBindings(ctx);
}

bool PassVolumetric::ensureResources(FrameContext &ctx)
{
    QRhi *rhi = ctx.rhi->rhi();
    QRhiRenderTarget *swapRt = ctx.rhi->swapchainRenderTarget();
    if (!rhi || !swapRt)
        return false;
    const QSize size = swapRt->pixelSize();
    if (size.isEmpty() || !ctx.smokeNoiseMap)
        return false;
    const RenderTargetCache::LightingTargets lighting = ctx.targets->getOrCreateLightingTarget(size, 1);
    const RenderTargetCache::GBufferTargets gbuf = ctx.targets->getOrCreateGBuffer(size, 1);
    if (!lighting.color || !gbuf.depth || !gbuf.color2)
        return false;

    if (m_compositePipeline
            && lighting.color == m_lightingColor
            && gbuf.depth == m_gbufDepth
            && gbuf.color2 == m_gbufPos
            && ctx.smokeNoiseMap == m_noiseMap
            && size == m_size)
        return true;

    releaseResources();

    // the alpha channel holds view distances: 8 bits are not enough
    if (!rhi->isTextureFormatSupported(QRhiTexture::RGBA16F, QRhiTexture::RenderTarget))
    {
        qWarning() << "PassVolumetric: RGBA16F render targets not supported, smoke volume disabled";
        return false;
    }

    const QSize volumeSize((size.width() + 1) / 2, (size.height() + 1) / 2);
    m_volumeTex = rhi->newTexture(QRhiTexture::RGBA16F, volumeSize, 1, QRhiTexture::RenderTarget);
    if (!m_volumeTex->create())
        return false;
    m_volumeRt = rhi->newTextureRenderTarget({ QRhiColorAttachment(m_volumeTex) });
    m_volumeRpDesc = m_volumeRt->newCompatibleRenderPassDescriptor();
    m_volumeRt->setRenderPassDescriptor(m_volumeRpDesc);
    if (!m_volumeRt->create())
        return false;

    // adds to what PassLighting drew
    m_compositeRt = rhi->newTextureRenderTarget({ QRhiColorAttachment(lighting.color) },
                                                QRhiTextureRenderTarget::PreserveColorContents);
    m_compositeRpDesc = m_compositeRt->newCompatibleRenderPassDescriptor();
    m_compositeRt->setRenderPassDescriptor(m_compositeRpDesc);
    if (!m_compositeRt->create())
        return false;

    m_ubo = rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(VolumeUniforms));
    if (!m_ubo->create())
        return false;

    m_pointSampler = rhi->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None,
                                     QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge);
    if (!m_pointSampler->create())
        return false;
    // the noise tiles seamlessly
    m_noiseSampler = rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None,
                                     QRhiSampler::Repeat, QRhiSampler::Repeat, QRhiSampler::Repeat);
    if (!m_noiseSampler->create())
        return false;
    m_gridSampler = rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None,
                                    QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge,
                                    QRhiSampler::ClampToEdge);
    if (!m_gridSampler->create())
        return false;

    const auto fragment = QRhiShaderResourceBinding::FragmentStage;
    m_compositeSrb = rhi->newShaderResourceBindings();
    m_compositeSrb->setBindings({
        QRhiShaderResourceBinding::uniformBuffer(0, fragment, m_ubo),
        QRhiShaderResourceBinding::sampledTexture(1, fragment, gbuf.depth, m_pointSampler),
        QRhiShaderResourceBinding::sampledTexture(2, fragment, gbuf.color2, m_pointSampler),
        QRhiShaderResourceBinding::sampledTexture(3, fragment, m_volumeTex, m_pointSampler)
    });
    if (!m_compositeSrb->create())
        return false;

    const QRhiShaderStage vs = ctx.shaders->loadStage(QRhiShaderStage::Vertex,
                                                      QStringLiteral(":/shaders/lighting.vert.qsb"));
    const QRhiShaderStage fsComposite = ctx.shaders->loadStage(QRhiShaderStage::Fragment,
                                                               QStringLiteral(":/shaders/volumetric_composite.frag.qsb"));
    if (!vs.shader().isValid() || !fsComposite.shader().isValid())
    {
        qWarning() << "PassVolumetric: failed to load the composite shaders";
        return false;
    }

    QRhiGraphicsPipeline::TargetBlend additive;
    additive.enable = true;
    additive.srcColor = QRhiGraphicsPipeline::One;
    additive.dstColor = QRhiGraphicsPipeline::One;
    additive.srcAlpha = QRhiGraphicsPipeline::Zero;
    additive.dstAlpha = QRhiGraphicsPipeline::One;
    QRhiGraphicsPipeline *composite = rhi->newGraphicsPipeline();
    composite->setShaderStages({ vs, fsComposite });
    composite->setCullMode(QRhiGraphicsPipeline::None);
    composite->setDepthTest(false);
    composite->setDepthWrite(false);
    composite->setTargetBlends({ additive });
    composite->setShaderResourceBindings(m_compositeSrb);
    composite->setRenderPassDescriptor(m_compositeRpDesc);
    if (!composite->create())
    {
        delete composite;
        return false;
    }
    m_compositePipeline = composite;

    m_lightingColor = lighting.color;
    m_gbufDepth = gbuf.depth;
    m_gbufPos = gbuf.color2;
    m_noiseMap = ctx.smokeNoiseMap;
    m_size = size;
    m_gbufWorldPos = gbuf.colorFormat == QRhiTexture::RGBA16F
            || gbuf.colorFormat == QRhiTexture::RGBA32F;
    return true;
}

// The march bindings depend on the light volume texture, recreated when
// the grid resolution changes: the march pipeline is rebuilt with them
bool PassVolumetric::ensureMarchBindings(FrameContext &ctx)
{
    QRhiTexture *gridTex = m_useGrid ? m_gridTex : m_noiseMap;
    if (m_marchPipeline && m_marchSrb && m_marchGridTex == gridTex)
        return true;

    delete m_marchPipeline;
    m_marchPipeline = nullptr;
    delete m_marchSrb;
    m_marchSrb = nullptr;
    m_marchGridTex = nullptr;

    QRhi *rhi = ctx.rhi->rhi();
    const auto fragment = QRhiShaderResourceBinding::FragmentStage;
    m_marchSrb = rhi->newShaderResourceBindings();
    m_marchSrb->setBindings({
        QRhiShaderResourceBinding::uniformBuffer(0, fragment, m_ubo),
        QRhiShaderResourceBinding::sampledTexture(1, fragment, m_gbufDepth, m_pointSampler),
        QRhiShaderResourceBinding::sampledTexture(2, fragment, m_gbufPos, m_pointSampler),
        QRhiShaderResourceBinding::sampledTexture(3, fragment, m_noiseMap, m_noiseSampler),
        // without patches the noise stands in: the shader does not read it
        QRhiShaderResourceBinding::sampledTexture(4, fragment, gridTex, m_gridSampler)
    });
    if (!m_marchSrb->create())
        return false;

    const QRhiShaderStage vs = ctx.shaders->loadStage(QRhiShaderStage::Vertex,
                                                      QStringLiteral(":/shaders/lighting.vert.qsb"));
    const QRhiShaderStage fs = ctx.shaders->loadStage(QRhiShaderStage::Fragment,
                                                      QStringLiteral(":/shaders/volumetric_area.frag.qsb"));
    if (!vs.shader().isValid() || !fs.shader().isValid())
    {
        qWarning() << "PassVolumetric: failed to load the smoke shaders";
        return false;
    }
    QRhiGraphicsPipeline *march = rhi->newGraphicsPipeline();
    march->setShaderStages({ vs, fs });
    march->setCullMode(QRhiGraphicsPipeline::None);
    march->setDepthTest(false);
    march->setDepthWrite(false);
    march->setShaderResourceBindings(m_marchSrb);
    march->setRenderPassDescriptor(m_volumeRpDesc);
    if (!march->create())
    {
        delete march;
        return false;
    }
    m_marchPipeline = march;
    m_marchGridTex = gridTex;
    return true;
}

bool PassVolumetric::ensureLightVolume(FrameContext &ctx)
{
    if (m_gridUnsupported)
        return false;
    QRhi *rhi = ctx.rhi->rhi();
    if (!rhi->isFeatureSupported(QRhi::Compute) || !rhi->isFeatureSupported(QRhi::ThreeDimensionalTextures))
    {
        qWarning() << "PassVolumetric: compute or 3D textures not supported, no smoke light from emitters";
        m_gridUnsupported = true;
        return false;
    }
    const RhiScene &scene = *ctx.scene;
    // the grid covers the smoke: the box and its falloff
    if (!scene.smokeVolumeEnabled())
        return false;
    const float falloff = qMax(0.0f, scene.smokeVolumeFalloff());
    const QVector3D gridMin = scene.smokeVolumeMin() - QVector3D(falloff, falloff, falloff);
    const QVector3D gridMax = scene.smokeVolumeMax() + QVector3D(falloff, falloff, falloff);
    const QVector3D extent = gridMax - gridMin;
    if (extent.x() <= 0.0f || extent.y() <= 0.0f || extent.z() <= 0.0f)
        return false;

    const float cell = qMax(kMinGridCell,
                            std::cbrt(extent.x() * extent.y() * extent.z() / float(kMaxGridCells)));
    const int dims[3] = {
        qBound(2, int(std::ceil(extent.x() / cell)), kMaxGridSide),
        qBound(2, int(std::ceil(extent.y() / cell)), kMaxGridSide),
        qBound(2, int(std::ceil(extent.z() / cell)), kMaxGridSide)
    };

    if (m_gridTex && (dims[0] != m_gridDims[0] || dims[1] != m_gridDims[1] || dims[2] != m_gridDims[2]))
        releaseLightVolume();

    if (!m_gridTex)
    {
        m_gridTex = rhi->newTexture(QRhiTexture::RGBA16F, dims[0], dims[1], dims[2], 1,
                                    QRhiTexture::ThreeDimensional | QRhiTexture::UsedWithLoadStore);
        if (!m_gridTex->create())
        {
            qWarning() << "PassVolumetric: failed to create the light volume, no smoke light from emitters";
            releaseLightVolume();
            m_gridUnsupported = true;
            return false;
        }
        m_gridDims[0] = dims[0];
        m_gridDims[1] = dims[1];
        m_gridDims[2] = dims[2];
        m_gridDirty = true;
        m_gridReady = false;
    }
    if (!m_patchBuffer)
    {
        m_patchBuffer = rhi->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer,
                                       kMaxPatches * sizeof(PatchGpu));
        if (!m_patchBuffer->create())
        {
            releaseLightVolume();
            return false;
        }
    }
    if (!m_gridUbo)
    {
        m_gridUbo = rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(GridUniforms));
        if (!m_gridUbo->create())
        {
            releaseLightVolume();
            return false;
        }
    }
    if (!m_gridPipeline)
    {
        const QRhiShaderStage cs = ctx.shaders->loadStage(QRhiShaderStage::Compute,
                                                          QStringLiteral(":/shaders/light_volume.comp.qsb"));
        if (!cs.shader().isValid())
        {
            qWarning() << "PassVolumetric: failed to load the light volume shader";
            m_gridUnsupported = true;
            return false;
        }
        const auto compute = QRhiShaderResourceBinding::ComputeStage;
        m_gridSrb = rhi->newShaderResourceBindings();
        m_gridSrb->setBindings({
            QRhiShaderResourceBinding::uniformBuffer(0, compute, m_gridUbo),
            QRhiShaderResourceBinding::bufferLoad(1, compute, m_patchBuffer),
            QRhiShaderResourceBinding::imageStore(2, compute, m_gridTex, 0)
        });
        if (!m_gridSrb->create())
        {
            releaseLightVolume();
            return false;
        }
        m_gridPipeline = rhi->newComputePipeline();
        m_gridPipeline->setShaderStage(cs);
        m_gridPipeline->setShaderResourceBindings(m_gridSrb);
        if (!m_gridPipeline->create())
        {
            releaseLightVolume();
            return false;
        }
    }

    if (gridMin != m_gridMin || gridMax != m_gridMax
            || scene.emissivePatchesRevision() != m_gridRevision)
        m_gridDirty = true;
    m_gridMin = gridMin;
    m_gridMax = gridMax;
    return true;
}

void PassVolumetric::releaseLightVolume()
{
    delete m_gridPipeline;
    m_gridPipeline = nullptr;
    delete m_gridSrb;
    m_gridSrb = nullptr;
    delete m_gridUbo;
    m_gridUbo = nullptr;
    delete m_patchBuffer;
    m_patchBuffer = nullptr;
    delete m_gridTex;
    m_gridTex = nullptr;
    m_gridDims[0] = m_gridDims[1] = m_gridDims[2] = 0;
    m_gridDirty = true;
    m_gridReady = false;
}

void PassVolumetric::releaseResources()
{
    delete m_compositePipeline;
    m_compositePipeline = nullptr;
    delete m_marchPipeline;
    m_marchPipeline = nullptr;
    delete m_compositeSrb;
    m_compositeSrb = nullptr;
    delete m_marchSrb;
    m_marchSrb = nullptr;
    m_marchGridTex = nullptr;
    delete m_gridSampler;
    m_gridSampler = nullptr;
    delete m_noiseSampler;
    m_noiseSampler = nullptr;
    delete m_pointSampler;
    m_pointSampler = nullptr;
    delete m_ubo;
    m_ubo = nullptr;
    delete m_compositeRt;
    m_compositeRt = nullptr;
    delete m_compositeRpDesc;
    m_compositeRpDesc = nullptr;
    delete m_volumeRt;
    m_volumeRt = nullptr;
    delete m_volumeRpDesc;
    m_volumeRpDesc = nullptr;
    delete m_volumeTex;
    m_volumeTex = nullptr;
    m_lightingColor = nullptr;
    m_gbufDepth = nullptr;
    m_gbufPos = nullptr;
    m_noiseMap = nullptr;
    m_size = QSize();
}

void PassVolumetric::execute(FrameContext &ctx)
{
    if (!m_active || !m_compositePipeline || !m_marchPipeline)
        return;
    QRhiCommandBuffer *cb = ctx.rhi->commandBuffer();
    if (!cb)
        return;
    QRhi *rhi = ctx.rhi->rhi();
    const RhiScene &scene = *ctx.scene;
    const Camera &camera = scene.camera();

    // light volume, when the patches or the smoke box changed
    if (m_useGrid && m_gridDirty)
    {
        const QVector<EmissivePatch> &patches = scene.emissivePatches();
        const int patchCount = qMin(int(patches.size()), kMaxPatches);
        if (patches.size() > kMaxPatches)
            qWarning() << "PassVolumetric: too many emissive patches" << patches.size()
                       << "- only" << kMaxPatches << "light the smoke";
        std::vector<PatchGpu> patchData(size_t(qMax(1, patchCount)));
        for (int i = 0; i < patchCount; ++i)
        {
            const EmissivePatch &patch = patches[i];
            patchData[i].centerWidth = QVector4D(patch.center, patch.size.x());
            patchData[i].normalHeight = QVector4D(patch.normal.normalized(), patch.size.y());
            patchData[i].right = QVector4D(patch.right.normalized(), 0.0f);
            patchData[i].radiance = QVector4D(patch.radiance, 0.0f);
        }
        GridUniforms grid;
        grid.gridMin = QVector4D(m_gridMin, float(patchCount));
        grid.gridMax = QVector4D(m_gridMax, kPatchLightRange);
        grid.dims = QVector4D(float(m_gridDims[0]), float(m_gridDims[1]), float(m_gridDims[2]), 0.0f);

        QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
        u->uploadStaticBuffer(m_patchBuffer, 0, quint32(patchData.size() * sizeof(PatchGpu)), patchData.data());
        u->updateDynamicBuffer(m_gridUbo, 0, sizeof(GridUniforms), &grid);
        cb->beginComputePass(u);
        cb->setComputePipeline(m_gridPipeline);
        cb->setShaderResources(m_gridSrb);
        cb->dispatch((m_gridDims[0] + kGridGroupSize - 1) / kGridGroupSize,
                     (m_gridDims[1] + kGridGroupSize - 1) / kGridGroupSize,
                     (m_gridDims[2] + kGridGroupSize - 1) / kGridGroupSize);
        cb->endComputePass();
        m_gridRevision = scene.emissivePatchesRevision();
        m_gridDirty = false;
        m_gridReady = true;
    }

    VolumeUniforms data = {};
    const QMatrix4x4 viewProj = rhi->clipSpaceCorrMatrix() * camera.projectionMatrix() * camera.viewMatrix();
    std::memcpy(data.invViewProj, viewProj.inverted().constData(), sizeof(data.invViewProj));
    data.cameraPos = QVector4D(camera.position(), scene.timeSeconds());
    const QVector4D depthParams = ctx.shadows ? ctx.shadows->shadowDepthParams : QVector4D(1.0f, 0.0f, 0.0f, 0.0f);
    data.depthParams = QVector4D(depthParams.x(), depthParams.y(), depthParams.z(),
                                 m_gbufWorldPos ? 1.0f : 0.0f);
    const QSize volumeSize = m_volumeTex->pixelSize();
    data.sizes = QVector4D(float(m_size.width()), float(m_size.height()),
                           float(volumeSize.width()), float(volumeSize.height()));
    data.smoke = QVector4D(scene.smokeAmount(),
                           scene.smokeNoiseEnabled() ? 1.0f : 0.0f,
                           qBound(0.0f, scene.smokeNoiseAmount(), 1.0f),
                           kAreaScattering);
    data.smokeVolMin = QVector4D(scene.smokeVolumeMin(), qMax(0.0f, scene.smokeVolumeFalloff()));
    data.smokeVolMax = QVector4D(scene.smokeVolumeMax(), scene.smokeVolumeEnabled() ? 1.0f : 0.0f);
    data.gridMin = QVector4D(m_gridMin, (m_useGrid && m_gridReady) ? 1.0f : 0.0f);
    data.gridMax = QVector4D(m_gridMax, 0.0f);

    int count = 0;
    for (const Light &light : scene.lights())
    {
        if (count >= kMaxVolumeLights)
            break;
        if (!scatteringLight(light))
            continue;
        data.lightPosRange[count] = QVector4D(light.position, light.range);
        data.lightColorIntensity[count] = QVector4D(light.color, light.intensity);
        data.lightDirWidth[count] = QVector4D(light.direction.normalized(), light.areaSize.x());
        data.lightRightHeight[count] = QVector4D(areaLightRight(light), light.areaSize.y());
        ++count;
    }
    data.flip = QVector4D(rhi->isYUpInFramebuffer() ? 0.0f : 1.0f,
                          rhi->isYUpInNDC() ? 0.0f : 1.0f,
                          qMax(1.0f, camera.farPlane()),
                          float(count));

    QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
    u->updateDynamicBuffer(m_ubo, 0, sizeof(VolumeUniforms), &data);

    cb->beginPass(m_volumeRt, QColor(0, 0, 0, 0), QRhiDepthStencilClearValue(1.0f, 0), u);
    cb->setGraphicsPipeline(m_marchPipeline);
    cb->setViewport(QRhiViewport(0, 0, float(volumeSize.width()), float(volumeSize.height())));
    cb->setShaderResources(m_marchSrb);
    cb->draw(3);
    cb->endPass();

    cb->beginPass(m_compositeRt, QColor(0, 0, 0, 0), QRhiDepthStencilClearValue(1.0f, 0));
    cb->setGraphicsPipeline(m_compositePipeline);
    cb->setViewport(QRhiViewport(0, 0, float(m_size.width()), float(m_size.height())));
    cb->setShaderResources(m_compositeSrb);
    cb->draw(3);
    cb->endPass();
}
