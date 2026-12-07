#pragma once
#include "Engine/Graphics/GPUData/TransformationMatrix.h"
#include "Engine/Graphics/GPUData/VertexData.h"
#include "Engine/Asset/Resource/Material/Material.h"
#include "Engine/SceneObject/SceneObject.h"
#include <wrl.h>
#include <d3d12.h>
#include <memory>
#include <Engine/Math/Vector4/Vector4.h>

/// <summary>
/// スプライト
/// </summary>
class Sprite final : public SceneObject {
public:
	Sprite(uint32_t id) : SceneObject(id) {};

	///
	/// スプライト読み込み時のSetter
	///
	
	/// <summary>
	/// インデックスリソース設定
	/// </summary>
	/// <param name="resource"></param>
	void SetIndexResource(const Microsoft::WRL::ComPtr<ID3D12Resource>& resource_) { indexResource_ = resource_; }

	/// <summary>
	/// IBV設定
	/// </summary>
	/// <param name="ibv"></param>
	void SetIBV(const D3D12_INDEX_BUFFER_VIEW& ibv) { indexBufferView_ = ibv; }

	/// <summary>
	/// VBV設定
	/// </summary>
	/// <param name="vbv"></param>
	void SetVBV(const D3D12_VERTEX_BUFFER_VIEW& vbv) { vertexBufferView_ = vbv; }

	/// <summary>
	/// 頂点リソース設定
	/// </summary>
	/// <param name="resource"></param>
	void SetVertexResource(const Microsoft::WRL::ComPtr<ID3D12Resource>& resource_) { vertexResource_ = resource_; }

	/// <summary>
	/// 頂点データ設定
	/// </summary>
	/// <param name="vertexData"></param>
	void SetVertexData(VertexData* vertexData) { vertexData_ = vertexData; }

	/// <summary>
	/// 座標変換データ設定
	/// </summary>
	/// <param name="transformMatrix"></param>
	void SetTransformData(TransformationMatrix* transformMatrix) { transformationData_ = transformMatrix; }

	/// <summary>
	/// 座標変換リソース設定
	/// </summary>
	/// <param name="resource"></param>
	void SetTransformResource(const Microsoft::WRL::ComPtr<ID3D12Resource>& resource_) { transformationResource_ = resource_; }

	/// <summary>
	/// material設定
	/// </summary>
	/// <param name="materialResource">マテリアル</param>
	void SetMaterial(std::unique_ptr<Material> material) {
		material_ = std::move(material);
	}

	void UpdateVertex();

	// 切り取り(テクスチャのピクセル単位)
	void SetTextureRect(float x, float y, float w, float h);
	// テクスチャの大きさ(ピクセル)
	Vector2 GetTextureSize() const;
	// テクスチャの差し替え(レンダーテクスチャを包んだTextureなども使える)
	void SetTexture(std::shared_ptr<Texture> texture) { material_->SetTexture(std::move(texture)); }

	void ImGuiEdit();

	//
	// アクセサ
	//

	// サイズ
	const Vector2& GetSize() const { return size_; }
	void SetSize(const Vector2& size) { size_ = size; }

	// 位置
	const Vector2& GetPosition() const { return position_; }
	void SetPosition(const Vector2& position) { position_ = position; UpdateVertex(); }

	// pivot
	const Vector2& GetPivot() { return pivot_; }
	void SetPivot(const Vector2& pivot) { pivot_ = pivot; UpdateVertex();}

	// 回転
	float GetRotation() const { return rotation_; }
	void SetRotation(float rotation) { rotation_ = rotation; }

	// 色
	Vector4 GetColor() const { return material_->GetData().color; }
	void SetColor(Vector4 color) { MaterialData data = material_->GetData(); data.color = color; material_->SetData(data); }

	const D3D12_INDEX_BUFFER_VIEW& GetIBV()const { return indexBufferView_; };
	const D3D12_VERTEX_BUFFER_VIEW& GetVBV() const { return vertexBufferView_; };
	D3D12_GPU_DESCRIPTOR_HANDLE GetTextureSRVHandle() const { return material_->GetTextureSRVHandle(); };
	const D3D12_GPU_VIRTUAL_ADDRESS GetCBV()const { return transformationResource_->GetGPUVirtualAddress(); };
	const D3D12_GPU_VIRTUAL_ADDRESS GetMaterialCBV()const { return material_->GetCBV()->GetGPUVirtualAddress(); };

	void UpdateMaterial() { material_->UpdateGPU(); }

private:
	Vector2 size_ = { 640.0f,360.0f };
	Vector2 position_ = {};
	Vector2 pivot_ = {};
	float rotation_ = 0.0f;
	bool debugKeepAspect_ = false;

	std::unique_ptr<Material> material_ = nullptr;

	Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_ = nullptr;
	D3D12_INDEX_BUFFER_VIEW indexBufferView_;
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_ = nullptr;
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView_;
	VertexData* vertexData_ = nullptr;
	Microsoft::WRL::ComPtr<ID3D12Resource> transformationResource_ = nullptr;
	TransformationMatrix* transformationData_ = nullptr;
};
