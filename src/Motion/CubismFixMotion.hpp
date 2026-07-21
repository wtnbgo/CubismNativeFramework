/**
 * Copyright(c) Live2D Inc. All rights reserved.
 *
 * Use of this source code is governed by the Live2D Open Software license
 * that can be found at https://www.live2d.com/eula/live2d-open-software-license-agreement_en.html.
 */

#pragma once

#include "ACubismMotion.hpp"
#include "Utils/CubismJson.hpp"
#include "Model/CubismModel.hpp"

#include <functional>

namespace Live2D { namespace Cubism { namespace Framework {

class CubismMotion;

/**
 * @brief 
 * 何もない状態からモーションブレンドするためのモーション
 * CubismMotion と同じ変数値を参照する
 */
class CubismFixMotion : public ACubismMotion
{

public:
    /**
     * @brief パラメータ情報
     * パラメータ情報の構造体。
     */
    struct FixParameter
    {
        CubismIdHandle      ParameterId;        ///< パラメータID
        csmFloat32          Value;              ///< 値
    };

    /**
     * @brief インスタンスの作成
     *
     * インスタンスを作成する。
     * @param[in]   motion  参照先モーション
     * @param[in]   GetParameter モーションパラメータデータ取得関数
     * @return  作成されたインスタンス
     */
    static CubismFixMotion* Create(const CubismMotion *motion, std::function<csmFloat32(CubismIdHandle handle)> GetParameter);

    /**
    * @brief モデルのパラメータの更新の実行
    *
    * モデルのパラメータ更新を実行する。
    *
    * @param[in]   model               対象のモデル
    * @param[in]   userTimeSeconds     デルタ時間の積算値[秒]
    * @param[in]   weight              モーションの重み
    * @param[in]   motionQueueEntry    CubismMotionQueueManagerで管理されているモーション
    */
    virtual void DoUpdateParameters(CubismModel* model, csmFloat32 userTimeSeconds, csmFloat32 weight, CubismMotionQueueEntry* motionQueueEntry);

private:
    CubismFixMotion();
    virtual ~CubismFixMotion();
    csmVector<FixParameter> _parameters;         ///< パラメータ情報リスト
};

}}}
