/**
 * Copyright(c) Live2D Inc. All rights reserved.
 *
 * Use of this source code is governed by the Live2D Open Software license
 * that can be found at https://www.live2d.com/eula/live2d-open-software-license-agreement_en.html.
 */

#include "CubismFixMotion.hpp"
#include "CubismMotionInternal.hpp"
#include "CubismMotion.hpp"

namespace Live2D { namespace Cubism { namespace Framework {

CubismFixMotion::CubismFixMotion()
{ 
    SetFadeInTime(0.0f);   // フェードイン
    SetFadeOutTime(1.0f); // フェードアウト
}

CubismFixMotion::~CubismFixMotion()
{ }

CubismFixMotion* 
CubismFixMotion::Create(const CubismMotion *motion,  std::function<csmFloat32(CubismIdHandle handle)> GetParameter)
{
    CubismFixMotion* fixmotion = CSM_NEW CubismFixMotion();

    const CubismMotionData *motionData = motion->_motionData;
    const csmVector<CubismMotionCurve>& curves = motionData->Curves;
    int c=0;
    for (;c <motionData->CurveCount && curves[c].Type != CubismMotionCurveTarget_Parameter; ++c) {
    }
    for (;c <motionData->CurveCount && curves[c].Type == CubismMotionCurveTarget_Parameter; ++c) {
        FixParameter item;
        item.ParameterId = curves[c].Id;
        item.Value       = GetParameter(curves[c].Id);
        fixmotion->_parameters.PushBack(item);
    }
    return fixmotion;
}

void CubismFixMotion::DoUpdateParameters(CubismModel* model, csmFloat32 userTimeSeconds, csmFloat32 weight, CubismMotionQueueEntry* motionQueueEntry)
{
    for (csmUint32 i = 0; i < _parameters.GetSize(); ++i)
    {
        FixParameter& parameter = _parameters[i];
        model->SetParameterValue(parameter.ParameterId, parameter.Value, weight);            // 絶対変化 上書き
    }
}

}}}
