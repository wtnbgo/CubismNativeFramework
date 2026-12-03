# CubismNativeFramework カスタム版

CubismNativeFramework (wtnbgo/CubismNativeFramework `custom` ブランチ) に加えられている
Live2D 公式からの変更点の一覧。公式 R5 同期点 (c5cc765) との diff および旧カスタム履歴
(`oldwork` ブランチ) を元に作成。

本書は**フレームワーク側の変更のみ**を対象とする。これらを利用するドライバ
(`live2ddriver`) 側の対応・TJS API・モザイクの利用手順は、ドライバリポジトリの
`README.md` を参照 (「CubismNativeFramework カスタムのドライバ側利用」/「モザイク描画 (ドライバ側)」)。

元となった旧カスタムコミット (Cubism 4 時代 → 2026-04〜07 に R5 へ移植):
`a2d5916` 目ぱち用パラメータ追加 / `2de563f` モーション制御の独自拡張 /
`ad271f0` m2lib整合 / `fa456e9` viewport調整 / `07f2115` GLAD対応 /
`d4f491d` モザイク対応 / `01aec92` パーツサポート

---

## 1. 差分モーション (MotionBlendType)

**目的**: メインモーションに重ねて再生する「差分モーション」(追加の揺れ・呼吸・部分アニメ等)。

- `CubismMotion::MotionBlendType` 追加: `MotionBlendType_Main` (上書き) / `MotionBlendType_Diff` (差分)
- `CubismMotion::Create(..., MotionBlendType blend)` 引数追加
- Diff モーションの `DoUpdateParameters`:
  - パラメータは `SetParameterValue` ではなく **`AddParameterValue` で加算合成**
  - モデルカーブ (不透明度等) と目ぱち/口ぱく関連カーブは**スルー**
- ファイル: `Motion/CubismMotion.{hpp,cpp}`

## 2. CubismFixMotion (新規クラス)

**目的**: 「何もない状態からモーションブレンドするためのモーション」。
モーション切替時に、対象パラメータの**現在値を固定値として保持**するモーションを合成し、
新モーションへのフェードを滑らかにつなぐ。

- `CubismFixMotion::Create(const CubismMotion *motion, GetParameter)` —
  参照モーションが動かすパラメータ集合の現在値をスナップショットして保持
- `DoUpdateParameters` は保持値を weight で反映するのみ
- ファイル: `Motion/CubismFixMotion.{hpp,cpp}` (新規)、`Motion/CMakeLists.txt`

## 3. モーション再生状態の複製 (クローンサポート)

**目的**: モデル/プレイヤーの `Clone()` で再生中モーションの状態ごと複製できるようにする。

- コピーコンストラクタ追加: `CubismMotionQueueManager` / `CubismMotionManager` /
  `CubismMotionQueueEntry`
- `CubismMotionQueueEntry` にヘルパ追加:
  - `CopyEntry(entry)` — 再生状態の全フィールド複写
  - `StartMotion(motion)` — autoDelete なしで motion を差し替え
  - `GetMotion()` / `GetFadeOutTime()`
- ファイル: `Motion/CubismMotionQueueManager.{hpp,cpp}`,
  `Motion/CubismMotionManager.{hpp,cpp}`, `Motion/CubismMotionQueueEntry.{hpp,cpp}`

## 4. ACubismMotion::UpdateParameters の拡張

- **model=NULL 呼び出しを許容**: 再生状態 (フェード/開始フラグ) だけ進めて
  パラメータ反映 (`DoUpdateParameters`) をスキップする (ドライバがエントリ強制開始のため
  `UpdateParameters(0, entry, time)` を呼ぶ)。
  **`if (model)` ガードを削除しないこと** (削除すると NULL アクセスでクラッシュ)
- 終了時刻超過時に `IsFinished(true)` を立てる後処理を追加
- ファイル: `Motion/ACubismMotion.cpp`

## 5. 目ぱち (EyeBlink) の拡張

**目的**: モーション再生中でも自然な自動瞬きを可能にする。

- `CubismEyeBlink::AddParameterId(id)` 追加 (対象パラメータの逐次追加)
- `UpdateParameters` の反映を `SetParameterValue` → **`MultiplyParameterValue`** に変更:
  モーション側の目の開閉カーブと乗算合成される (モーションが目を閉じているときに
  自動瞬きが目を開けてしまう問題の対策)
- ファイル: `Effect/CubismEyeBlink.{hpp,cpp}`

## 6. 表情パラメータの外部参照 (ForeachParameters)

**目的**: 表情の「固定反映」(FixExpression)。表情モーションを再生せず、
パラメータ値として直接モデルへ焼き込むための列挙口。

- `CubismExpressionMotion::ForeachParameters(functor)` 追加
  (protected の `_parameters` をテンプレートファンクタで列挙)
- ファイル: `Motion/CubismExpressionMotion.hpp`

## 7. パラメータ/パーツの表示名取得

- `CubismModel::GetParameterName(index)` / `GetPartName(index)` 追加
  (Core の名称テーブルへのアクセス)
- ファイル: `Model/CubismModel.{hpp,cpp}`
- ※cdi3.json (DisplayInfo) の表示名とは別系統。

## 8. モザイク描画

アートメッシュの形状で背後の描画内容をピクセレートして上書きするカスタム描画。
フレームワーク側の機構は本書末尾の「モザイク描画 (フレームワーク機構)」を参照。

- `Model/CubismModel`: `EntryMosaicArtMesh` / `IsUsingMosaic` / `IsMosaicDrawable` / `_mosaicDrawables`
- `Rendering/CubismRenderer.hpp`: `CubismBlendMode_Mosaic` enum (互換用に残置、判定には未使用)
- `Rendering/OpenGL/CubismRenderer_OpenGLES2`: 画面キャプチャ機構・SetMosaicParam
- `Rendering/OpenGL/CubismShader_OpenGLES2`: モザイクシェーダ3種 (ソース埋め込み)

## 9. D3D9: アルファテスト状態の保存/復帰

**目的**: m2lib (エモートエンジン) と同一デバイスで併用した際に
`D3DRS_ALPHAFUNC` の状態が壊れないようにする (旧コミット「m2libとの整合」)。

- `CubismRenderState_D3D9::SetZEnable` に `D3DCMPFUNC afunc` 引数を追加し、
  ZEnable と併せて `D3DRS_ALPHAFUNC` も Save/Restore 対象に
- `CubismRenderer_D3D9::SetViewportSize` (viewport 設定の構造調整)
- ファイル: `Rendering/D3D9/CubismRenderState_D3D9.{hpp,cpp}`,
  `Rendering/D3D9/CubismRenderer_D3D9.{hpp,cpp}`

## 10. GLAD (GLES2) ビルド対応

**目的**: Windows で ANGLE (glad ローダ) 経由の GLES2 ビルドを可能にする

- `CSM_TARGET_GLAD_ES2` マクロで `<glad/gles2.h>` をインクルード
- ファイル: `Rendering/OpenGL/CubismRenderer_OpenGLES2.hpp`,
  `CubismRenderTarget_OpenGLES2.hpp`, シェーダの `#version` 分岐等

## 11. 診断用 GL エラープローブ

- `CubismRenderer_OpenGLES2.cpp` の描画パス各段 (`DoDrawModel:enter` /
  `SetupShaderProgramFor*` / `glDrawElements` 等) に `CheckGLError` を配置
- **NDEBUG (Release) では無効化**されるため製品版に影響なし
- Debug ビルドのログで GL エラーの発生箇所ラベルを特定できる

## 12. メッシュ出力レンダラ (Rendering/Mesh)

**目的**: グラフィックス API を持たない描画先 (別のエンジンの 2D メッシュ描画口など) へ渡せるようにする

- `CubismRenderer_Mesh` は描画しない。描画順にそろえた «メッシュ (頂点・UV・頂点色・インデックス) +
  テクスチャ + 合成モード + マスク» の列 (`CubismMeshDrawList`) を作り、`ICubismMeshSink::DrawMeshList` へ渡す
- テクスチャは `BindTexture(no, void*)` で登録した値をそのまま列に入れる (中身は受け取り側が持つ)
- マスクはステンシル前提の 2 値: `MaskBegin` (空にする) → `MaskShape` (形。白・不透明の頂点) → `Draw` の
  `Mask_Inside` / `Mask_Outside`。同じマスクが続くときは作り直さない
- 5.3 以降のオフスクリーンは使わない。オフスクリーンの不透明度は子へ掛け、子が Normal / Over なら一番近い
  オフスクリーンの合成モードを子へ移す。合成モードは種類をそのまま渡し、描けないものの近似は受け取り側に任せる
- モザイク対象 (§8) と裏面の省略はフラグで渡す
- CMake で `FRAMEWORK_SOURCE=Mesh` を選ぶと組み込まれる
- ファイル: `Rendering/Mesh/CubismRenderer_Mesh.{hpp,cpp}`, `Rendering/Mesh/CMakeLists.txt`

---

## 更新時の注意

- upstream (Live2D/CubismNativeFramework) 追従時は、上記の各カスタムが
  マージで消えていないか確認すること。特に:
  - `ACubismMotion::UpdateParameters` の `if (model)` ガード (§4)
  - `CubismEyeBlink` の Multiply 反映 (§5)
  - `CubismMotion` の blend 分岐 (§1)
- シェーダファイル (`Rendering/OpenGL/Shaders/`) を更新したら、ドライバ側で
  埋め込みヘッダの再生成が必要 (手順はドライバ `README.md` 参照)。

---

# モザイク描画 (フレームワーク機構)

モザイク描画 (§8) のフレームワーク側実装。メッシュ形状で背後の描画内容をピクセレート
(モザイク化) して上書きする。※モデルへの指定方法・TJS API・ドライバ側処理は
ドライバ `README.md`「モザイク描画 (ドライバ側)」を参照。

## モザイク対象の登録・判定

- `CubismModel::EntryMosaicArtMesh(id)`: ArtMesh の CubismId を Core モデルの
  drawable index に変換して `_mosaicDrawables` マップへ登録
- `CubismModel::IsMosaicDrawable(drawableIndex)`: 描画時の対象判定に使用。
  ※ブレンドモード enum (旧実装の `CubismBlendMode_Mosaic=5`) は使わない。
  Cubism 5 Core の `csmColorBlendType_Darken=5` と値が衝突するため R5 移植時に独立クエリへ変更した
- `CubismModel::IsUsingMosaic()`: モデルがモザイク対象メッシュを持つか

## 画面キャプチャ

- `CubismRenderer_OpenGLES2::DoDrawModel` が `IsUsingMosaic()` の場合に
  `CreateCaptureTexture()` で描画バッファと同サイズの RGBA テクスチャを準備
- `DrawDrawable` がモザイク対象メッシュの描画直前に `CaptureScreen()`
  (glCopyTexSubImage2D) で現在のフレームバッファ内容を `_captureTexture` へコピー
- セルサイズは `SetMosaicParam(x, y)` / `GetMosaicX()` / `GetMosaicY()`

## シェーダ

`CubismShader_OpenGLES2::SetupShaderProgramForMosaic` が専用シェーダを選択:

- テクスチャ0 = 画面キャプチャ (メッシュ自身のテクスチャ/UV は使わない。形状のみ利用)
- `u_mosaicParam` = (バッファ幅 / x, バッファ高 / y) = 画面を覆うセルの個数
- クリッピングマスク有/反転の 3 変種 (ShaderNames_Mosaic / MosaicMasked / MosaicMaskedInverted)
- ブレンドは乗算済アルファの通常合成、出力 alpha は 1.0 固定

頂点シェーダで `gl_Position` からスクリーン座標 (0..1) を算出:

```glsl
v_screenCoord = (gl_Position.xy / gl_Position.w + vec2(1.0)) / 2.0;
```

フラグメントシェーダでセル中心をサンプリングしてピクセレート:

```glsl
vec2 texCoord = (ceil(v_screenCoord * u_mosaicParam) - vec2(0.5)) / u_mosaicParam;
vec4 color = texture2D(s_texture0, texCoord) * u_baseColor;
color.a = 1.0;
```

※旧実装 (Cubism4 時代) はセル境界 `ceil(uv*n)/n` をサンプリングしていた。
R5 移植時にセル中心 `-0.5` に改善 (半セル分のずれ解消)。w 除算も追加。

## 実装ファイル (フレームワーク)

| ファイル | 内容 |
|---|---|
| `Model/CubismModel.{hpp,cpp}` | EntryMosaicArtMesh / IsMosaicDrawable / IsUsingMosaic |
| `Rendering/OpenGL/CubismRenderer_OpenGLES2.{hpp,cpp}` | キャプチャ機構 (CreateCaptureTexture / CaptureScreen)・SetMosaicParam / GetMosaicX/Y |
| `Rendering/OpenGL/CubismShader_OpenGLES2.{hpp,cpp}` | モザイクシェーダ3種 (ソース埋め込み)・SetupShaderProgramForMosaic |

## 制約・注意

- キャプチャは「モザイク対象メッシュの描画直前まで」の内容が対象。同一モデル内で
  モザイクメッシュより後に描かれるメッシュはモザイクに映り込まない
- モザイク対象メッシュが複数ある場合、メッシュごとに描画直前キャプチャが走る
  (対象数ぶん glCopyTexSubImage2D が発生する)
- キャプチャテクスチャは描画バッファサイズ変更時に自動再生成される
- 出力 alpha=1.0 のため、透明背景に対してモザイクを描くと不透明になる点に注意
