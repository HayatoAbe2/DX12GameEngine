#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Data/DataIssue.h"
#include "Editor/JsonEntryList.h"
#include "Objects/Attack/AttackData.h"

class AttackTester;

/// <summary>
/// 攻撃エディタ(ImGui)。敵の攻撃(Attacks.json)と、攻撃で使う弾(Bullets.json)を編集して保存する
/// 保存する前の内容を、その場で試し撃ちできる
/// </summary>
class AttackEditor {
public:
	AttackEditor();

	void Draw();

	// 試し撃ちに使う(持ち主は GameScene)
	void SetTester(AttackTester* tester);

	// 保存・削除した後に呼ばれる(ゲームの攻撃データの再読み込み用)
	void SetOnApplied(std::function<void()> onApplied) { onApplied_ = std::move(onApplied); }
	// 攻撃の名前を変えた後に呼ばれる(引数は前の名前と新しい名前)
	void SetOnAttackRenamed(std::function<void(const std::string&, const std::string&)> onRenamed) { onAttackRenamed_ = std::move(onRenamed); }
	// 召喚する敵の候補(登録されている敵の名前)を返す処理
	void SetEnemyNames(std::function<std::vector<std::string>()> enemyNames) { enemyNames_ = std::move(enemyNames); }
	// 敵の名前が変わったので、編集中の内容も合わせる(ファイルは書き換え済み)
	void RenameEnemy(const std::string& oldName, const std::string& newName);

private:
	using AttackList = JsonEntryList<AttackData>;
	using BulletList = JsonEntryList<BulletData>;

	// 試し撃ち用に、選択中の攻撃へ編集中の弾の設定を入れる(撃てなければ nullptr)
	std::shared_ptr<const AttackData> MakeTestAttack();

	// 攻撃の問題点(使っている弾の問題も含む)
	std::vector<DataIssue> ValidateAttack(const AttackData& attack);
	// 弾を使っている攻撃の名前(編集中の内容と、保存済みの内容の両方を見る)
	std::vector<std::string> FindBulletUsers(const std::string& bulletKey) const;

	void Reload();
	bool SaveAttack(AttackList::Entry& entry);	// 使っている弾の未保存の変更も保存する
	bool SaveBullet(BulletList::Entry& entry);
	void RenameAttack(const std::string& newKey);
	void RenameBullet(const std::string& newKey);
	void NotifyApplied() { if (onApplied_) { onApplied_(); } }

	// 画面
	void DrawTestBar();
	void DrawAttackTab();
	void DrawBulletTab();
	void DrawAttack(AttackList::Entry& entry);
	void DrawShots(AttackData& attack);
	void DrawShot(AttackShot& shot);
	void DrawBullet(BulletList::Entry& entry);

	AttackList attacks_;
	BulletList bullets_;

	AttackTester* tester_ = nullptr;
	bool openBulletTab_ = false;	// 次の描画で弾のタブへ移る

	// ポップアップ用
	std::string nameInput_;
	bool openReloadPopup_ = false;

	std::string status_;	// 直前の操作結果
	std::function<void()> onApplied_;
	std::function<std::vector<std::string>()> enemyNames_;
	std::function<void(const std::string&, const std::string&)> onAttackRenamed_;
};
