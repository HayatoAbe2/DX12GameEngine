#pragma once
#include "Engine/Asset/Resource/Material/Material.h"
#include "Engine/Graphics/GPUData/VertexData.h"
#include "Engine/Graphics/GPUData/InstanceGPUData.h"
#include "Engine/Asset/Resource/Texture.h"
#include "Engine/SceneObject/Model/Mesh.h"
#include "Engine/SceneObject/Model/ModelData.h"
#include "Engine/SceneObject/Transform.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/SceneObject/Model/Node.h"
#include "Engine/SceneObject/SceneObject.h"

#include <d3d12.h>
#include <wrl.h>
#include <vector>
#include <string>

class Renderer;
class Camera;
class BufferManager;
class DescriptorSlot;
class ConstantBufferManager;
class SRVManager;

/// <summary>
/// インスタンシング描画用のモデル
/// </summary>
class InstancedModel final : public SceneObject {
public:
	InstancedModel(uint32_t id) : SceneObject(id) {};

	///
	/// モデル読み込み時のSetter
	///

	// インスタンス描画用
	int GetNumInstance() { return numInstance_; }
	// GPUのバッファに入る数(これを超えて追加したときは、描画時に作り直す)
	int GetInstanceCapacity() const { return instanceCapacity_; }
	bool NeedsInstanceBufferGrow() const { return numInstance_ > instanceCapacity_; }

	// インスタンスの追加・削除(数の上限はない。GPUのバッファは描画時に足りなければ作り直す)
	void AddInstance(const Transform& transform, const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f });
	void RemoveInstance(int index);

	/// <summary>
	/// インスタンス用のバッファとSRVを、capacity 個分で作る(作り直す)
	/// </summary>
	/// <returns>前のバッファ(GPUが使い終わるまで残すため、呼び出し側で遅延解放する)</returns>
	Microsoft::WRL::ComPtr<ID3D12Resource> CreateInstanceBuffer(BufferManager* bufferManager, SRVManager* srvManager, int capacity);

	const D3D12_GPU_DESCRIPTOR_HANDLE& GetParticleSRVHandle() const { return instanceSRVHandleGPU_; }
	void SetSRVHandle(D3D12_GPU_DESCRIPTOR_HANDLE srvHandleGPU) { instanceSRVHandleGPU_ = srvHandleGPU; }
	// インスタンス用SRVのディスクリプタを保持する(破棄時に解放される)
	void SetInstanceSRVSlot(std::shared_ptr<DescriptorSlot> slot) { instanceSRVSlot_ = std::move(slot); }

	const Microsoft::WRL::ComPtr<ID3D12Resource>& GetInstanceResource() const { return instanceTransformationResource_; }
	void SetInstanceResource(Microsoft::WRL::ComPtr<ID3D12Resource> resource) {
		instanceTransformationResource_ = resource;
	}

	void SetTransforms(int index, const Transform& transform) {
		if (index < 0 || index >= numInstance_) return;
		transforms_[index] = transform;
	}
	// 全インスタンスを置き換える(数も合わせる)
	void SetTransforms(std::vector<Transform> transforms) {
		transforms_ = std::move(transforms);
		instanceColor_.resize(transforms_.size(), { 1.0f, 1.0f, 1.0f, 1.0f });
		instanceUV_.resize(transforms_.size(), kDefaultUVTransform);
		numInstance_ = static_cast<int>(transforms_.size());
	}
	void SetScale(int index, const Vector3& scale) {
		if (index < 0 || index >= numInstance_) return;
		transforms_[index].scale = scale;
	}
	void SetRotate(int index, const Vector3& rotate) {
		if (index < 0 || index >= numInstance_) return;
		transforms_[index].rotate = rotate;
	}
	void SetTranslate(int index, const Vector3& translate) {
		if (index < 0 || index >= numInstance_) return;
		transforms_[index].translate = translate;
	}

	const std::vector<Transform>& GetTransforms() const { return transforms_; }
	void SetInstanceTransformData(InstancedModelGPUData* data) { instanceTransformationData_ = data; }
	const D3D12_GPU_VIRTUAL_ADDRESS GetInstanceCBV()const { return instanceTransformationResource_->GetGPUVirtualAddress(); }

	void UpdateInstanceTransform(Camera* camera, const std::vector<Transform>& transforms, std::vector<Vector4>& color);
	void UpdateInstanceTransformWithNode(Camera* camera, const Matrix4x4& nodeWorld, const std::vector<Vector4>& colors);

	// データの設定
	void CopyModelData(std::shared_ptr<ModelData> data, BufferManager* bufferManager, ConstantBufferManager* cBufferManager);

	// 根ノードを設定
	void SetRootNode(std::unique_ptr<ModelNode> rootNode) { rootNode_ = std::move(rootNode); }

	void SetDirectoryPath(std::string directoryPath) { directory_ = directoryPath; }


	// データの取得
	std::shared_ptr<ModelData> GetData() { return data_; }

	// マテリアル
	Material* GetMaterial(int index) { return material_[index].get(); }

	// マテリアルにかける色
	void SetInstanceColor(int index, Vector4 color) { if (static_cast<size_t>(index) < instanceColor_.size()) instanceColor_[index] = color; }
	const std::vector<Vector4>& GetInstanceColor() const { return instanceColor_; }

	// インスタンスごとのUV(scale: テクスチャを何倍に並べるか、offset: ずらす量。マテリアルのUV変換はこのあとに掛かる)
	void SetInstanceUV(int index, const Vector2& scale, const Vector2& offset) {
		if (static_cast<size_t>(index) < instanceUV_.size()) { instanceUV_[index] = { scale.x, scale.y, offset.x, offset.y }; }
	}
	// ずらす量だけ変える(スクロール用)
	void SetInstanceUVOffset(int index, const Vector2& offset) {
		if (static_cast<size_t>(index) < instanceUV_.size()) { instanceUV_[index].z = offset.x; instanceUV_[index].w = offset.y; }
	}
	const std::vector<Vector4>& GetInstanceUV() const { return instanceUV_; }

	// rootNode取得
	ModelNode* GetRootNode() { return rootNode_.get(); }

	const std::string& GetDirectoryPath() { return directory_; }


private:

	// モデルデータ
	std::shared_ptr<ModelData> data_ = nullptr;

	// マテリアル
	std::vector<std::unique_ptr<Material>> material_{};

	// インスタンスごとに掛ける色
	std::vector<Vector4> instanceColor_;
	// インスタンスごとのUV(xy: スケール、zw: オフセット)
	std::vector<Vector4> instanceUV_;
	static constexpr Vector4 kDefaultUVTransform = { 1.0f, 1.0f, 0.0f, 0.0f };

	// 根ノード
	std::unique_ptr<ModelNode> rootNode_{};

	// 複数体描画用（必要なときだけ使う）
	int numInstance_ = 0;
	int instanceCapacity_ = 0; // GPUのバッファに入る数
	D3D12_GPU_DESCRIPTOR_HANDLE instanceSRVHandleGPU_;
	std::shared_ptr<DescriptorSlot> instanceSRVSlot_;
	std::vector<Transform> transforms_;
	Microsoft::WRL::ComPtr<ID3D12Resource> instanceTransformationResource_ = nullptr;
	InstancedModelGPUData* instanceTransformationData_ = nullptr;

	std::string directory_;
};

