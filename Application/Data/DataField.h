#pragma once

// 調整できる値1つ分の情報(読み書きとエディタの表示で共通)
struct DataField {
	const char* key;	// jsonの名前
	const char* label;	// エディタの名前
	float min;
	float max;
	float speed;			// エディタでドラッグしたときに動く量
	bool isRate = false;	// 割合か(説明文では % で出す)
};
