#include "InstancedModel.h"
#include "Engine/Scene/Camera/Camera.h"
#include "Engine/Graphics/GPUResource/BufferManager/BufferManager.h"
#include "Engine/Graphics/GPUResource/ConstantBufferManager/ConstantBufferManager.h"
#include "Engine/Graphics/GPUResource/SRVManager/SRVManager.h"
#include <algorithm>
#include <cassert>

void InstancedModel::AddInstance(const Transform& transform, const Vector4& color) {
	transforms_.push_back(transform);
	instanceColor_.push_back(color);
	instanceUV_.push_back(kDefaultUVTransform);
	numInstance_ = static_cast<int>(transforms_.size());
}

void InstancedModel::RemoveInstance(int index) {
	if (index < 0 || index >= numInstance_) { return; }
	transforms_.erase(transforms_.begin() + index);
	instanceColor_.erase(instanceColor_.begin() + index);
	instanceUV_.erase(instanceUV_.begin() + index);
	numInstance_ = static_cast<int>(transforms_.size());
}

Microsoft::WRL::ComPtr<ID3D12Resource> InstancedModel::CreateInstanceBuffer(BufferManager* bufferManager, SRVManager* srvManager, int capacity) {
	capacity = (std::max)(capacity, 1); // 0個のバッファは作れない

	Microsoft::WRL::ComPtr<ID3D12Resource> oldResource = std::move(instanceTransformationResource_);

	// バッファ(単位行列を書き込んでおく)
	instanceTransformationResource_ = bufferManager->CreateUploadBuffer(sizeof(InstancedModelGPUData) * capacity);
	instanceTransformationData_ = nullptr;
	instanceTransformationResource_->Map(0, nullptr, reinterpret_cast<void**>(&instanceTransformationData_));
	for (int i = 0; i < capacity; ++i) {
		instanceTransformationData_[i].World = MakeIdentity4x4();
		instanceTransformationData_[i].WVP = MakeIdentity4x4();
		instanceTransformationData_[i].WorldInverseTranspose = MakeIdentity4x4();
		instanceTransformationData_[i].Color = { 1.0f, 1.0f, 1.0f, 1.0f };
		instanceTransformationData_[i].UVTransform = kDefaultUVTransform;
	}

	// SRV(前のスロットは、差し替えると SRVManager がフレームの終わりに解放する)
	auto slot = srvManager->AllocateSlot();
	srvManager->CreateStructuredBufferSRV(slot->GetIndex(), instanceTransformationResource_.Get(), UINT(capacity), sizeof(InstancedModelGPUData));
	instanceSRVHandleGPU_ = srvManager->GetGPUHandle(slot->GetIndex());
	instanceSRVSlot_ = std::move(slot);

	instanceCapacity_ = capacity;
	return oldResource;
}

void InstancedModel::CopyModelData(std::shared_ptr<ModelData> data, BufferManager* bufferManager, ConstantBufferManager* cBufferManager) {
	// データ設定
	data_ = data;

	// 現在のマテリアルを共通マテリアルからコピー
	for (int i = 0; i < data->defaultMaterials_.size(); ++i) {
		auto newMat = std::make_unique<Material>(*data->defaultMaterials_[i].get());
		newMat->Initialize(bufferManager, data->defaultMaterials_[i]->GetData().useTexture, data->defaultMaterials_[i]->GetData().enableLighting);
		newMat->SetData(data->defaultMaterials_[i]->GetData());
		newMat->SetTexture(data->defaultMaterials_[i]->GetTexture());
		material_.push_back(std::move(newMat));
	}
}

void InstancedModel::UpdateInstanceTransform(Camera* camera, const std::vector<Transform>& transforms, std::vector<Vector4>& color) {
	numInstance_ = static_cast<int>(transforms.size());
	assert(numInstance_ <= instanceCapacity_ && "描画の前にバッファを作り直していない");
	// WVPMatrixを作る
	for (int i = 0; i < (std::min)(numInstance_, instanceCapacity_); ++i) {
		Matrix4x4 worldMatrix = MakeAffineMatrix(transforms[i]);
		Matrix4x4 worldViewProjectionMatrix = Multiply(worldMatrix, Multiply(camera->viewMatrix_, camera->projectionMatrix_));
		instanceTransformationData_[i].WVP = worldViewProjectionMatrix;
		instanceTransformationData_[i].World = worldMatrix;
		instanceTransformationData_[i].WorldInverseTranspose = Transpose(Inverse(worldMatrix));
		instanceTransformationData_[i].Color = color[i];
		instanceTransformationData_[i].UVTransform = i < int(instanceUV_.size()) ? instanceUV_[i] : kDefaultUVTransform;
	}
}

void InstancedModel::UpdateInstanceTransformWithNode(Camera* camera, const Matrix4x4& nodeWorld, const std::vector<Vector4>& colors) {
	assert(numInstance_ <= instanceCapacity_ && "描画の前にバッファを作り直していない");
	for (int i = 0; i < numInstance_; ++i) {
		Matrix4x4 instanceWorld = MakeAffineMatrix(transforms_[i]);
		Matrix4x4 world = instanceWorld * nodeWorld;

		instanceTransformationData_[i].World = world;
		instanceTransformationData_[i].WVP =
			world * camera->viewMatrix_ * camera->projectionMatrix_;
		instanceTransformationData_[i].WorldInverseTranspose =
			Transpose(Inverse(world));

		instanceTransformationData_[i].Color = colors[i];
		instanceTransformationData_[i].UVTransform = i < int(instanceUV_.size()) ? instanceUV_[i] : kDefaultUVTransform;
	}
}
