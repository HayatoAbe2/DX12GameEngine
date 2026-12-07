#pragma once
#include "GameCommon.h"
#include "Objects/Weapon/WeaponStatus.h"
#include <map>
#include <memory>
#include <string>

class RenderTexture;
class Texture;
class Sprite;
class Model;
class WeaponManager;

/// <summary>
/// 武器アイコン(モデルを横から描いたテクスチャ)の作成と管理
/// GameScene が持ち、UI からは WeaponIcons::Get() で使う
/// 「モデル名 + 補正」ごとに1回だけ描いて使い回す。描き終わるまでは代わりの画像を表示する
/// </summary>
class WeaponIcons {
public:
	// 見た目
	enum class Style {
		Silhouette,	// 黒一色のシルエット
		Lit,		// 通常のライティング
	};

	WeaponIcons();
	~WeaponIcons();
	WeaponIcons(const WeaponIcons&) = delete;
	WeaponIcons& operator=(const WeaponIcons&) = delete;

	// GameScene が持っているもの
	static WeaponIcons& Get();

	// 武器のアイコン(描き終わったら中身がレンダーテクスチャに差し替わる)
	std::shared_ptr<Texture> GetTexture(const WeaponData& data);

	// 武器データにある武器のアイコンを、先に描いておくよう予約する
	void Prepare(const WeaponManager& weaponManager);

	// まだ描いていないアイコンを描く(描画中に毎フレーム呼ぶ。1フレームに1つ)
	void BakePending();

	// 見た目(変えるとすべて描き直す)
	Style GetStyle() const { return style_; }
	void SetStyle(Style style);

	// 見た目の切り替えと、描いたアイコンの一覧
	void DrawImGui();

	// アイコンを区別するキー(モデル名 + 補正)
	static std::string MakeKey(const std::string& modelName, const WeaponModelOffset& offset);

private:
	struct Entry {
		std::string modelName;
		WeaponModelOffset offset;
		std::shared_ptr<Texture> texture;				// UI のスプライトが持つ。中身は代わりの画像 → レンダーテクスチャ
		std::unique_ptr<RenderTexture> renderTexture;
		bool baked = false;		// 今の見た目で描き終わった
		bool missing = false;	// モデルが無い(代わりの画像のまま)
	};

	// 1つ描く
	void Bake(Entry& entry);
	// どのスプライトも使っていないものを消す(数が多くなったとき)
	void RemoveUnused();

	std::map<std::string, Entry> entries_;
	std::shared_ptr<Texture> fallback_;		// 代わりの画像
	std::unique_ptr<Camera> camera_;
	std::unique_ptr<Model> bakedModel_;		// 描いたモデル(GPU が使い終わる次のフレームまで持つ)
	Style style_ = Style::Silhouette;

	static inline WeaponIcons* instance_ = nullptr;
};

/// <summary>
/// UI に置く武器アイコン(レア度の色の枠 + 武器の絵)
/// 以前の画像アイコン(灰色の枠 + 黒シルエットをレア度の色で染める)と同じ見た目になるように描く
/// </summary>
class WeaponIconSprite {
public:
	WeaponIconSprite();
	~WeaponIconSprite();

	// 表示する武器(同じ武器なら何もしない)
	void SetWeapon(const WeaponData& data);

	// 枠の色(レア度の色)
	void SetColor(const Vector4& color) { color_ = color; }
	// 位置・大きさ・基準点(Sprite と同じ)
	void SetPosition(const Vector2& position) { position_ = position; }
	void SetSize(const Vector2& size) { size_ = size; }
	void SetPivot(const Vector2& pivot) { pivot_ = pivot; }
	const Vector2& GetSize() const { return size_; }

	void Draw();

private:
	// 枠(上下左右)、中、武器の絵
	enum Part { kTop, kBottom, kLeft, kRight, kInner, kWeapon, kPartCount };
	std::array<std::unique_ptr<Sprite>, kPartCount> parts_;

	std::string key_;	// 表示中の武器(モデル名 + 補正)
	Vector4 color_ = { 1.0f, 1.0f, 1.0f, 1.0f };
	Vector2 position_{};
	Vector2 size_ = { 64.0f, 64.0f };
	Vector2 pivot_{};

	// 以前の画像(120px)に合わせた見た目
	static constexpr float kBorderRate = 8.0f / 120.0f;		// 枠の太さ(大きさに対する割合)
	static constexpr float kBorderShade = 0.352f;			// 枠の明るさ(画像の sRGB 160 をリニアにした値)
	static constexpr float kInnerShade = 0.552f;			// 中の明るさ(sRGB 196)
	static constexpr float kInnerAlpha = 104.0f / 255.0f;	// 中の不透明度
};
