/**
 * Copyright(c) Live2D Inc. All rights reserved.
 *
 * Use of this source code is governed by the Live2D Open Software license
 * that can be found at https://www.live2d.com/eula/live2d-open-software-license-agreement_en.html.
 */

#pragma once

// メッシュ出力レンダラ (カスタム拡張)
//   グラフィックス API を一切使わないレンダラ。描画する代わりに «テクスチャ付き 2D メッシュ +
//   合成モード + マスク» の描画列 (CubismMeshDrawList) を作り、ICubismMeshSink へ渡す。
//   実際の描画 (シェーダー・パイプライン・ステンシル) は受け取った側が行う。
//
//   マスクはステンシル前提の 2 値で表す (MaskBegin でステンシルを空にし、MaskShape の形を
//   書き、Draw の mask で内側/外側を選ぶ)。テクスチャへ描く本家のマスクより縁が硬くなる。
//   5.3 以降のオフスクリーンは使わない。オフスクリーンの不透明度は子の描画へ掛け、合成モードは
//   子が Normal / Over のときに一番近いオフスクリーンの指定を子へ移す。オフスクリーンに付いたマスクは
//   使わない。合成モードは種類をそのまま渡すので、描ける範囲で近似する (描けないものを省く) のは
//   受け取った側の仕事。

#include "../CubismRenderer.hpp"
#include "CubismFramework.hpp"
#include "Type/csmVector.hpp"
#include "Type/csmMap.hpp"

//------------ LIVE2D NAMESPACE ------------
namespace Live2D { namespace Cubism { namespace Framework { namespace Rendering {

/**
 * @brief 描画列の 1 項目
 */
struct CubismMeshCommand
{
    enum Type
    {
        Type_Draw = 0,        ///< メッシュを描く
        Type_MaskBegin = 1,   ///< マスクを作り始める (ステンシルを空にする)
        Type_MaskShape = 2,   ///< マスクの形を書く (テクスチャの α が閾値を超えるところ)
    };

    enum Mask
    {
        Mask_None = 0,        ///< マスクを使わない
        Mask_Inside = 1,      ///< 直前に作ったマスクの内側だけに描く
        Mask_Outside = 2,     ///< 直前に作ったマスクの外側だけに描く (反転マスク)
    };

    enum Flag
    {
        Flag_Culling = 0x01,  ///< 裏面を描かない (表は CCW。描画先の座標系で判断すること)
        Flag_Mosaic = 0x02,   ///< モザイク対象 (カスタム拡張)。描画先の取り込みが要る
    };

    csmInt32 type;            ///< Type_*
    csmInt32 drawableIndex;   ///< 元の Drawable
    void* texture;            ///< BindTexture で登録した値 (無ければ NULL)
    csmInt32 colorBlend;      ///< 色の合成 (Core::csmColorBlendType_*。Normal ならオフスクリーンの指定)
    csmInt32 alphaBlend;      ///< α の合成 (Core::csmAlphaBlendType_*。Over ならオフスクリーンの指定)
    csmInt32 mask;            ///< Type_Draw のとき Mask_*
    csmUint32 flags;          ///< Flag_*
    csmUint32 firstIndex;     ///< インデックス配列の開始位置
    csmUint32 indexCount;
    csmInt32 baseVertex;      ///< インデックスに足す値
    csmFloat32 screenColor[3];///< スクリーン色 (rgb + s - rgb * s)
};

/**
 * @brief 1 モデル 1 回ぶんの描画列
 *
 * 頂点の色はテクスチャの色に掛ける値 (乗算色 × モデル色、α は不透明度)。
 * テクスチャは «そのままの α» (IsPremultipliedAlpha() なら掛け済み)。
 * Type_MaskShape の頂点は白・不透明。
 */
struct CubismMeshDrawList
{
    csmFloat32 mvp[16];               ///< モデル座標 → クリップ座標 (列優先。CubismMatrix44 と同じ並び)
    csmUint32 renderTargetWidth;      ///< SetRenderTargetSize の値
    csmUint32 renderTargetHeight;
    csmBool premultipliedAlpha;       ///< テクスチャが α 掛け済みか
    const csmFloat32* positions;      ///< x, y を vertexCount 組 (モデル座標)
    const csmFloat32* texCoords;      ///< u, v を vertexCount 組 (画像の左上が 0,0)
    const csmUint32* colors;          ///< 頂点色 (メモリ上 R,G,B,A)
    csmUint32 vertexCount;
    const csmUint32* indices;         ///< 三角形の列
    csmUint32 indexCount;
    const CubismMeshCommand* commands;
    csmUint32 commandCount;
};

/**
 * @brief 描画列の受け取り口
 */
class ICubismMeshSink
{
public:
    virtual ~ICubismMeshSink() {}

    /**
     * @brief 描画列を受け取る。配列は呼び出しの間だけ有効
     */
    virtual void DrawMeshList(const CubismMeshDrawList& list) = 0;
};

/**
 * @brief メッシュ出力レンダラ
 */
class CubismRenderer_Mesh : public CubismRenderer
{
    friend class CubismRenderer;

public:
    /**
     * @brief 描画列の渡し先を設定する (NULL なら何もしない)
     */
    void SetSink(ICubismMeshSink* sink) { _sink = sink; }

    /**
     * @brief テクスチャを登録する。値は描画列の texture にそのまま入る
     */
    void BindTexture(csmUint32 modelTextureNo, void* texture);

    /**
     * @brief 登録したテクスチャを外す
     */
    void ClearTextures();

    /**
     * @brief 描画列を作って渡す (DrawModel から呼ばれる)
     */
    virtual void DoDrawModel();

protected:
    CubismRenderer_Mesh(csmUint32 width, csmUint32 height);
    virtual ~CubismRenderer_Mesh();

    virtual void SaveProfile() {}
    virtual void RestoreProfile() {}
    virtual void BeforeDrawModelRenderTarget() {}
    virtual void AfterDrawModelRenderTarget() {}

private:
    CubismRenderer_Mesh(const CubismRenderer_Mesh&);
    CubismRenderer_Mesh& operator=(const CubismRenderer_Mesh&);

    // drawable の頂点を足す (white なら白・不透明)。戻り値は先頭の頂点番号
    csmUint32 AppendVertices(csmInt32 drawableIndex, csmBool white, const CubismTextureColor& color);
    // drawable のインデックスを足す。戻り値は先頭位置
    csmUint32 AppendIndices(csmInt32 drawableIndex);
    // drawable が属するオフスクリーンをたどり、不透明度を掛け、合成モードが Normal / Over なら
    // 一番近いオフスクリーンの指定に置き換える
    void ResolveOffscreen(csmInt32 drawableIndex, csmFloat32& opacity, csmInt32& colorBlend, csmInt32& alphaBlend) const;
    // 直前に作ったマスクと同じか
    csmBool IsSameMask(csmInt32 drawableIndex) const;

    ICubismMeshSink* _sink;
    csmMap<csmInt32, void*> _textures;

    csmVector<csmFloat32> _positions;
    csmVector<csmFloat32> _texCoords;
    csmVector<csmUint32> _colors;
    csmVector<csmUint32> _indices;
    csmVector<CubismMeshCommand> _commands;
    csmVector<csmInt32> _sortedIndexList;
    csmInt32 _lastMaskDrawable;     ///< 直前にマスクを作った drawable (-1 なら無し)
};

}}}}
//------------ LIVE2D NAMESPACE ------------
