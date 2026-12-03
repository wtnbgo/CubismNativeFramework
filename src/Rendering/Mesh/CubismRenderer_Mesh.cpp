/**
 * Copyright(c) Live2D Inc. All rights reserved.
 *
 * Use of this source code is governed by the Live2D Open Software license
 * that can be found at https://www.live2d.com/eula/live2d-open-software-license-agreement_en.html.
 */

#include "CubismRenderer_Mesh.hpp"
#include "Model/CubismModel.hpp"
#include "Rendering/csmBlendMode.hpp"

#include <string.h>

//------------ LIVE2D NAMESPACE ------------
namespace Live2D { namespace Cubism { namespace Framework { namespace Rendering {

namespace {

csmUint32 ToByte(csmFloat32 v)
{
    if (v <= 0.0f) return 0;
    if (v >= 1.0f) return 255;
    return static_cast<csmUint32>(v * 255.0f + 0.5f);
}

// メモリ上 R,G,B,A の 32bit 値
csmUint32 PackRGBA(csmFloat32 r, csmFloat32 g, csmFloat32 b, csmFloat32 a)
{
    const csmUint8 bytes[4] = {
        static_cast<csmUint8>(ToByte(r)), static_cast<csmUint8>(ToByte(g)),
        static_cast<csmUint8>(ToByte(b)), static_cast<csmUint8>(ToByte(a)) };
    csmUint32 v;
    memcpy(&v, bytes, sizeof(v));
    return v;
}

}

CubismRenderer* CubismRenderer::Create(csmUint32 width, csmUint32 height)
{
    return CSM_NEW CubismRenderer_Mesh(width, height);
}

void CubismRenderer::StaticRelease()
{
}

CubismRenderer_Mesh::CubismRenderer_Mesh(csmUint32 width, csmUint32 height)
    : CubismRenderer(width, height)
    , _sink(NULL)
    , _lastMaskDrawable(-1)
{
}

CubismRenderer_Mesh::~CubismRenderer_Mesh()
{
}

void CubismRenderer_Mesh::BindTexture(csmUint32 modelTextureNo, void* texture)
{
    _textures[static_cast<csmInt32>(modelTextureNo)] = texture;
}

void CubismRenderer_Mesh::ClearTextures()
{
    _textures.Clear();
}

csmUint32 CubismRenderer_Mesh::AppendVertices(csmInt32 drawableIndex, csmBool white, const CubismTextureColor& color)
{
    const CubismModel* model = GetModel();
    const csmUint32 base = static_cast<csmUint32>(_positions.GetSize() / 2);
    const csmInt32 count = model->GetDrawableVertexCount(drawableIndex);
    const Core::csmVector2* pos = model->GetDrawableVertexPositions(drawableIndex);
    const Core::csmVector2* uv = model->GetDrawableVertexUvs(drawableIndex);
    const csmUint32 rgba = white ? PackRGBA(1.0f, 1.0f, 1.0f, 1.0f) : PackRGBA(color.R, color.G, color.B, color.A);
    for (csmInt32 i = 0; i < count; ++i)
    {
        _positions.PushBack(pos[i].X);
        _positions.PushBack(pos[i].Y);
        // Cubism の UV は下が 0。画像の左上を 0,0 に直す
        _texCoords.PushBack(uv[i].X);
        _texCoords.PushBack(1.0f - uv[i].Y);
        _colors.PushBack(rgba);
    }
    return base;
}

csmUint32 CubismRenderer_Mesh::AppendIndices(csmInt32 drawableIndex)
{
    const CubismModel* model = GetModel();
    const csmUint32 first = static_cast<csmUint32>(_indices.GetSize());
    const csmInt32 count = model->GetDrawableVertexIndexCount(drawableIndex);
    const csmUint16* idx = model->GetDrawableVertexIndices(drawableIndex);
    for (csmInt32 i = 0; i < count; ++i)
    {
        _indices.PushBack(idx[i]);
    }
    return first;
}

void CubismRenderer_Mesh::ResolveOffscreen(csmInt32 drawableIndex, csmFloat32& opacity, csmInt32& colorBlend, csmInt32& alphaBlend) const
{
    const CubismModel* model = GetModel();
    if (model->GetOffscreenCount() <= 0)
    {
        return;
    }
    const csmInt32* partParents = model->GetPartParentPartIndices();
    const csmInt32* partOffscreens = model->GetPartOffscreenIndices();
    if (partParents == NULL || partOffscreens == NULL)
    {
        return;
    }
    const csmInt32 partCount = model->GetPartCount();
    csmInt32 part = model->GetDrawableParentPartIndex(static_cast<csmUint32>(drawableIndex));
    // 親をたどる (壊れたデータで回り続けないよう回数を切る)
    for (csmInt32 guard = 0; part >= 0 && part < partCount && guard < partCount; ++guard)
    {
        const csmInt32 offscreen = partOffscreens[part];
        if (offscreen >= 0)
        {
            opacity *= model->GetOffscreenOpacity(offscreen);
            const csmBlendMode blend = model->GetOffscreenBlendModeType(offscreen);
            if (colorBlend == Core::csmColorBlendType_Normal)
            {
                colorBlend = blend.GetColorBlendType();
            }
            if (alphaBlend == Core::csmAlphaBlendType_Over)
            {
                alphaBlend = blend.GetAlphaBlendType();
            }
        }
        part = partParents[part];
    }
}

csmBool CubismRenderer_Mesh::IsSameMask(csmInt32 drawableIndex) const
{
    if (_lastMaskDrawable < 0)
    {
        return false;
    }
    const CubismModel* model = GetModel();
    const csmInt32* maskCounts = model->GetDrawableMaskCounts();
    const csmInt32** masks = model->GetDrawableMasks();
    const csmInt32 count = maskCounts[drawableIndex];
    if (count != maskCounts[_lastMaskDrawable])
    {
        return false;
    }
    return memcmp(masks[drawableIndex], masks[_lastMaskDrawable], sizeof(csmInt32) * count) == 0;
}

void CubismRenderer_Mesh::DoDrawModel()
{
    CubismModel* model = GetModel();
    if (model == NULL || _sink == NULL)
    {
        return;
    }

    _positions.Clear();
    _texCoords.Clear();
    _colors.Clear();
    _indices.Clear();
    _commands.Clear();
    _lastMaskDrawable = -1;

    const csmInt32 drawableCount = model->GetDrawableCount();
    const csmInt32 offscreenCount = model->GetOffscreenCount();
    const csmInt32 totalCount = drawableCount + (offscreenCount > 0 ? offscreenCount : 0);
    const csmInt32* renderOrder = model->GetRenderOrders();
    const csmInt32* maskCounts = model->GetDrawableMaskCounts();
    const csmInt32** masks = model->GetDrawableMasks();

    // 描画順に並べる (オフスクリーンは使わないので drawable だけを拾う)
    _sortedIndexList.Clear();
    _sortedIndexList.Resize(totalCount, -1);
    for (csmInt32 i = 0; i < drawableCount; ++i)
    {
        const csmInt32 order = renderOrder[i];
        if (order >= 0 && order < totalCount)
        {
            _sortedIndexList[order] = i;
        }
    }

    const CubismTextureColor modelColor = GetModelColor();

    for (csmInt32 n = 0; n < totalCount; ++n)
    {
        const csmInt32 drawableIndex = _sortedIndexList[n];
        if (drawableIndex < 0)
        {
            continue;
        }
        if (!model->GetDrawableDynamicFlagIsVisible(drawableIndex))
        {
            continue;
        }

        // 合成モードは drawable のもの。Normal / Over なら属するオフスクリーンのうち一番近い指定を使う
        const csmBlendMode blend = model->GetDrawableBlendModeType(drawableIndex);
        csmFloat32 opacity = model->GetDrawableOpacity(drawableIndex);
        csmInt32 colorBlend = blend.GetColorBlendType();
        csmInt32 alphaBlend = blend.GetAlphaBlendType();
        ResolveOffscreen(drawableIndex, opacity, colorBlend, alphaBlend);
        void* texture = NULL;
        const csmInt32 textureIndex = model->GetDrawableTextureIndex(drawableIndex);
        if (_textures.IsExist(textureIndex))
        {
            texture = _textures[textureIndex];
        }

        // マスク: 直前と同じ形なら作り直さない
        csmInt32 mask = CubismMeshCommand::Mask_None;
        const csmInt32 maskCount = maskCounts[drawableIndex];
        if (maskCount > 0)
        {
            if (!IsSameMask(drawableIndex))
            {
                CubismMeshCommand begin;
                memset(&begin, 0, sizeof(begin));
                begin.type = CubismMeshCommand::Type_MaskBegin;
                begin.drawableIndex = drawableIndex;
                _commands.PushBack(begin);

                for (csmInt32 m = 0; m < maskCount; ++m)
                {
                    const csmInt32 maskIndex = masks[drawableIndex][m];
                    if (maskIndex < 0 || maskIndex >= drawableCount)
                    {
                        continue;
                    }
                    // 本家と同じく、頂点が更新されていない (信頼できない) マスクは書かない
                    if (!model->GetDrawableDynamicFlagVertexPositionsDidChange(maskIndex))
                    {
                        continue;
                    }
                    CubismMeshCommand shape;
                    memset(&shape, 0, sizeof(shape));
                    shape.type = CubismMeshCommand::Type_MaskShape;
                    shape.drawableIndex = maskIndex;
                    const csmInt32 maskTexture = model->GetDrawableTextureIndex(maskIndex);
                    shape.texture = _textures.IsExist(maskTexture) ? _textures[maskTexture] : NULL;
                    shape.flags = model->GetDrawableCulling(maskIndex) != 0 ? CubismMeshCommand::Flag_Culling : 0;
                    shape.baseVertex = static_cast<csmInt32>(AppendVertices(maskIndex, true, modelColor));
                    shape.firstIndex = AppendIndices(maskIndex);
                    shape.indexCount = static_cast<csmUint32>(model->GetDrawableVertexIndexCount(maskIndex));
                    _commands.PushBack(shape);
                }
                _lastMaskDrawable = drawableIndex;
            }
            mask = model->GetDrawableInvertedMask(drawableIndex) ? CubismMeshCommand::Mask_Outside : CubismMeshCommand::Mask_Inside;
        }

        if (opacity <= 0.0f)
        {
            continue;
        }

        const Core::csmVector4 multiply = model->GetDrawableMultiplyColor(drawableIndex);
        const Core::csmVector4 screen = model->GetDrawableScreenColor(drawableIndex);
        CubismTextureColor color(
            multiply.X * modelColor.R, multiply.Y * modelColor.G, multiply.Z * modelColor.B,
            opacity * modelColor.A);

        CubismMeshCommand draw;
        memset(&draw, 0, sizeof(draw));
        draw.type = CubismMeshCommand::Type_Draw;
        draw.drawableIndex = drawableIndex;
        draw.texture = texture;
        draw.colorBlend = colorBlend;
        draw.alphaBlend = alphaBlend;
        draw.mask = mask;
        draw.flags = (model->GetDrawableCulling(drawableIndex) != 0 ? CubismMeshCommand::Flag_Culling : 0)
                   | (model->IsMosaicDrawable(drawableIndex) ? CubismMeshCommand::Flag_Mosaic : 0);
        draw.baseVertex = static_cast<csmInt32>(AppendVertices(drawableIndex, false, color));
        draw.firstIndex = AppendIndices(drawableIndex);
        draw.indexCount = static_cast<csmUint32>(model->GetDrawableVertexIndexCount(drawableIndex));
        draw.screenColor[0] = screen.X;
        draw.screenColor[1] = screen.Y;
        draw.screenColor[2] = screen.Z;
        _commands.PushBack(draw);
    }

    CubismMeshDrawList list;
    memset(&list, 0, sizeof(list));
    CubismMatrix44 mvp = GetMvpMatrix();
    memcpy(list.mvp, mvp.GetArray(), sizeof(list.mvp));
    list.renderTargetWidth = _modelRenderTargetWidth;
    list.renderTargetHeight = _modelRenderTargetHeight;
    list.premultipliedAlpha = IsPremultipliedAlpha();
    list.positions = _positions.GetSize() ? _positions.GetPtr() : NULL;
    list.texCoords = _texCoords.GetSize() ? _texCoords.GetPtr() : NULL;
    list.colors = _colors.GetSize() ? _colors.GetPtr() : NULL;
    list.vertexCount = static_cast<csmUint32>(_colors.GetSize());
    list.indices = _indices.GetSize() ? _indices.GetPtr() : NULL;
    list.indexCount = static_cast<csmUint32>(_indices.GetSize());
    list.commands = _commands.GetSize() ? _commands.GetPtr() : NULL;
    list.commandCount = static_cast<csmUint32>(_commands.GetSize());
    _sink->DrawMeshList(list);
}

}}}}
//------------ LIVE2D NAMESPACE ------------
