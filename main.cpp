#include <Novice.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "FontRenderer.h"

const char kWindowTitle[] = "1262_きゅーてぃーきゃっとかうんたー";

// ==================================================
// 定数
// ==================================================
const int kScreenW = 1280;
const int kScreenH = 720;

const float kGravity = 0.8f;
const float kMoveSpeed = 6.0f;
const float kJumpPower = -17.0f;
const float kMaxFall = 20.0f;
const float kPi = 3.14159265f;
// ステージ3の弾幕用に拡張
const int kMaxEBullets = 256;
// ステージ3のレーザー用
const int kMaxLasers = 32;
const int kPlatformNum = 4;

const int kPlayerMaxHp = 5;
const int kIntroFrames = 180;
// ステージ数
const int kTotalStages = 3;

const float kBreakDamageMultipliers[kTotalStages] = { 1.5f, 2.0f, 2.5f };
// ブレイク時の行動停止フレーム数 (3秒)
const int kBreakDuration = 360;
// どの関数からでも使えるように音データ用の変数を上に置いておく
int SwingaswordSound = -1;
int ParrytriggeredSound = -1;
int dashSound = -1;

// ==================================================
// 構造体
// ==================================================
struct Player {
	float x, y;
	float vx, vy;
	float w, h;
	bool onGround;
	int dir;
	int hp;
	int invincible;
	// 二段ジャンプ(使用回数)
	int jumpCount;
	int dashTimer;
	int dashDir;
	int dashCooldown;
	int airDashLeft;
	int parryTimer;
	int parryCooldown;
	int parryFlash;
	// ---- 近接攻撃 ----
	int atkTimer;     // 攻撃の残りフレーム
	int atkStep;      // コンボの段数(地上:1〜8, 空中:1〜4)
	bool atkAir;      // 空中攻撃か
	bool atkHit;      // この一振りがボスに当たったか
	int atkHi, atkLo; // 判定が出るフレーム範囲(atkTimerがこの範囲内)
	int atkDmg;
	int comboWindow;  // 次の段を入力できる猶予(この間は空中に留まる)
	int airComboLeft; // 空中コンボ開始権(着地で回復)

	//ステージ１のエネミーの吹き飛ばし用の変数
	int knockbackTimer; // 吹き飛ばされ中のフレーム数
	float knockbackVx;  // 吹き飛ばし時の横速度
};

struct EBullet {
	float x, y, vx, vy, r;
	bool active;
	bool wave;
	bool reflected;
	bool meteor;
	bool rareMeteor;
	// ---- ステージ3用拡張 ----
	bool unparryable;       // true: 弾2（パリィ不可）, false: 弾1（パリィ可能）
	bool useGravity;        // 重力落下するか
	bool spawnLaserOnLand;  // 着弾地点から縦レーザーを放つか
	bool waitTimeStop;      // 時間停止解除待ちか
	float aimX, aimY;       // 時間停止解除後に向かうターゲット座標
	float launchSpeed;      // 時間停止解除後の弾速
};

// 登場演出用コウモリ
const int kMaxIntroBats = 120;
struct IntroBat {
	float x, y;
	float vx, vy;
	bool active;
};
// 登場演出用パーティクル
const int kMaxIntroParticles = 40;
struct IntroParticle {
	float x, y;
	float vx, vy;
	float size;
	int timer;
	int maxTimer;
	unsigned int color;
};

struct Laser {
	bool active;
	float x1, y1, x2, y2; // 始点・終点（予告線・レーザー共通）
	float width;          // レーザーの幅
	int warnTimer;        // 予告時間（>0 の間は予告線のみ）
	int activeTimer;      // 照射時間（warnTimer==0 になってから減少）
	bool spawnSpread;     // 照射開始時に着弾点から16方向弾を放つか
	bool spawnedSpread;   // 16方向弾を放ち済みか
	bool movingVertical;  // 画面端から移動する縦レーザーか
	float vx;             // 移動速度
	bool airPhaseThrough; // プレイヤーが地面にいない時のみ半透明＆判定消滅
};

struct Platform {
	float x, y, w; // 上面のみ判定
};

struct Boss {
	float x, y, w, h;
	float vx, vy;
	int hp;
	int maxHp;
	// 現在のブレイクゲージ
	int breakGauge;
	// 最大ブレイクゲージ
	int maxBreakGauge;
	// ブレイク状態か
	bool isBroken;
	// ブレイク残り時間
	int breakTimer;
	int state;
	int timer;
	int dir;
	int flash;
	// 0:スナイパー, 1:クラッシャー, 2:ウィザード
	int type;
	//ステージ１のボス用変数
	bool isRareMeteor; //今回のメテオ攻撃がレアか
	int hitCount;      //ステージ1の吹き飛ばしカウンター用
	int repelEffectTimer; //吹き飛ばしエフェクトの残り時間
	float repelEffectX, repelEffectY; //エフェクトの発生位置
	float aimAngle;        //照準レーザーの角度
	int muzzleFlashTimer;  //発射時の光の輪の残り時間
	//撃破アニメーション用
	bool isDying;          // やられ演出中か
	int dieTimer;          // やられ演出の経過フレーム

	// ---- ステージ3専用AI変数 ----
	bool hidden;            // 画面から消えているか
	int phase;              // 1: HP60%以上, 2: HP60%未満
	int patternPool[16];    // 未実行の行動リスト（重み付き）
	int patternCount;       // リスト内の残り行動数
	int currentPattern;     // 実行中の行動ID
	int subState;           // 行動内のサブステップ
	int subTimer;           // 行動内のサブタイマー
	float targetX, targetY; // 移動目標座標
	float startX, startY;   // 移動開始座標
	float angleOffset;      // 連続弾の角度オフセット
	int repeatCount;        // 行動内の繰り返し回数
	int timeStopTimer;      // 時間停止残りフレーム
	int timeStopPrepTimer;  // 時間停止前の1秒の溜め用タイマー
};

// ダメージ数字の表示
const int kMaxDamagePopups = 16;
const int kDamagePopupFrames = 45;

struct DamagePopup {
	float x, y;
	int damage;
	int timer;
	bool isCritical;
};
// 死亡時のパーティクル
struct DeathParticle {
	float x, y;
	float vx, vy;
	float size;
	unsigned int color;
};
const int kMaxDeathParticles = 24;

//それぞれのシーン
enum Scene { kTitle, kStageSelect, kPlay, kTutorial, kGameOver, kVictory };

// ==================================================
// 描画ヘルパー(画面シェイク対応)
// ==================================================
static int gShakeX = 0;
static int gShakeY = 0;
//画面反転用の関数

bool isScreenReversex = false;
bool isScreenReversey = false;
bool isReverseAttackUsed = false;

float ReverseX(float x, float w = 0.0f) {
	if (isScreenReversex) {
		return kScreenW - x - w;
	}
	return x;
}

float ReverseY(float y, float h = 0.0f) {
	if (isScreenReversey) {
		return kScreenH - y - h;
	}
	return y;
}
static void Rect(float x, float y, float w, float h, unsigned int color) {
	float rx = ReverseX(x, w);
	float ry = ReverseY(y, h);
	Novice::DrawBox(static_cast<int>(rx) + gShakeX, static_cast<int>(ry) + gShakeY, static_cast<int>(w), static_cast<int>(h), 0.0f, color, kFillModeSolid);
}
static void Circle(float x, float y, float r, unsigned int color) {
	float rx = ReverseX(x, 0.0f);
	float ry = ReverseY(y, 0.0f);
	Novice::DrawEllipse(static_cast<int>(rx) + gShakeX, static_cast<int>(ry) + gShakeY, static_cast<int>(r), static_cast<int>(r), 0.0f, color, kFillModeSolid);
}

static void PrintfCenter(int centerX, int y, const char* format, ...) {
	char buf[512];
	va_list args;
	va_start(args, format);
	vsnprintf(buf, sizeof(buf), format, args);
	va_end(args);
	GetFont().Draw(centerX - GetFont().Width(buf) / 2, y, buf);
}

// ==================================================
// 共通関数
// ==================================================
static bool HitBox(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
	return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

static bool HitLineBox(float x1, float y1, float x2, float y2, float lineRadius, float bx, float by, float bw, float bh) {
	float minX = bx - lineRadius;
	float maxX = bx + bw + lineRadius;
	float minY = by - lineRadius;
	float maxY = by + bh + lineRadius;

	float dx = x2 - x1;
	float dy = y2 - y1;
	float t0 = 0.0f;
	float t1 = 1.0f;

	float p[4] = { -dx, dx, -dy, dy };
	float q[4] = { x1 - minX, maxX - x1, y1 - minY, maxY - y1 };

	for (int i = 0; i < 4; i++) {
		if (fabsf(p[i]) < 1e-6f) {
			if (q[i] < 0.0f) return false;
		}
		else {
			float r = q[i] / p[i];
			if (p[i] < 0.0f) {
				if (r > t1) return false;
				if (r > t0) t0 = r;
			}
			else {
				if (r < t0) return false;
				if (r < t1) t1 = r;
			}
		}
	}
	return t0 <= t1;
}

static bool LandOnPlatform(const Platform* plats, int platCount, float x, float w, float prevBottom, float newBottom, float* landY) {
	for (int i = 0; i < platCount; i++) {
		const Platform& p = plats[i];
		if (x + w > p.x && x < p.x + p.w && prevBottom <= p.y && newBottom >= p.y) {
			*landY = p.y;
			return true;
		}
	}
	return false;
}

static float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void SpawnDamagePopup(DamagePopup* popups, const Boss& boss, int damage, bool isCritical = false) {
	for (int i = 0; i < kMaxDamagePopups; i++) {
		if (popups[i].timer <= 0) {
			popups[i].x = boss.x + boss.w * 0.5f + static_cast<float>(rand() % 41 - 20);
			popups[i].y = boss.y - 20.0f;
			popups[i].damage = damage;
			popups[i].timer = kDamagePopupFrames;
			popups[i].isCritical = isCritical;
			return;
		}
	}
}

static void DamageBossBreak(Boss& boss, int amount, int& shake) {
	if (boss.isBroken || boss.hp <= 0) return;

	boss.breakGauge -= amount;
	if (boss.breakGauge <= 0) {
		boss.breakGauge = 0;
		boss.isBroken = true;
		boss.breakTimer = kBreakDuration;
		boss.vx = 0.0f;
		boss.vy = 0.0f;
		boss.state = 0;
		boss.hidden = false;
		boss.timeStopTimer = 0;
		boss.timeStopPrepTimer = 0;
		boss.flash = 15;
		shake = 20;
	}
}

static void FireEBullet(
	EBullet* arr,
	float x, float y,
	float vx, float vy,
	float r,
	bool wave,
	bool meteor = false,
	bool unparryable = false,
	bool useGravity = false,
	bool spawnLaserOnLand = false,
	bool rareMeteor = false
) {
	for (int i = 0; i < kMaxEBullets; i++) {
		if (!arr[i].active) {
			arr[i].active = true;
			arr[i].x = x;
			arr[i].y = y;
			arr[i].vx = vx;
			arr[i].vy = vy;
			arr[i].r = r;
			arr[i].wave = wave;
			arr[i].reflected = false;
			arr[i].meteor = meteor;
			arr[i].rareMeteor = rareMeteor;
			arr[i].unparryable = unparryable;
			arr[i].useGravity = useGravity;
			arr[i].spawnLaserOnLand = spawnLaserOnLand;
			arr[i].waitTimeStop = false;
			arr[i].aimX = 0.0f;
			arr[i].aimY = 0.0f;
			arr[i].launchSpeed = 0.0f;
			return;
		}
	}
}

static void FireAngle(EBullet* arr, float x, float y, float angle, float speed, float r, bool unparryable = false) {
	FireEBullet(arr, x, y, cosf(angle) * speed, sinf(angle) * speed, r, false, false, unparryable);
}

static void CalcRayEnd(float sx, float sy, float angle, float groundY, float* outX, float* outY) {
	float dx = cosf(angle);
	float dy = sinf(angle);
	float minT = 10000.0f;

	if (dx > 1e-5f) {
		float t = (kScreenW - sx) / dx;
		if (t > 0.0f && t < minT) minT = t;
	}
	else if (dx < -1e-5f) {
		float t = (0.0f - sx) / dx;
		if (t > 0.0f && t < minT) minT = t;
	}

	if (dy > 1e-5f) {
		float t = (groundY - sy) / dy;
		if (t > 0.0f && t < minT) minT = t;
	}
	else if (dy < -1e-5f) {
		float t = (0.0f - sy) / dy;
		if (t > 0.0f && t < minT) minT = t;
	}

	*outX = sx + dx * minT;
	*outY = sy + dy * minT;
}

static void SpawnLaser(
	Laser* lasers,
	float x1, float y1, float x2, float y2,
	float width,
	int warnTimer, int activeTimer,
	bool spawnSpread = false,
	bool movingVertical = false,
	float vx = 0.0f,
	bool airPhaseThrough = false
) {
	for (int i = 0; i < kMaxLasers; i++) {
		if (!lasers[i].active) {
			lasers[i].active = true;
			lasers[i].x1 = x1;
			lasers[i].y1 = y1;
			lasers[i].x2 = x2;
			lasers[i].y2 = y2;
			lasers[i].width = width;
			lasers[i].warnTimer = warnTimer;
			lasers[i].activeTimer = activeTimer;
			lasers[i].spawnSpread = spawnSpread;
			lasers[i].spawnedSpread = false;
			lasers[i].movingVertical = movingVertical;
			lasers[i].vx = vx;
			lasers[i].airPhaseThrough = airPhaseThrough;
			return;
		}
	}
}

static void RefillStage3Patterns(Boss& boss) {
	int idx = 0;
	boss.patternPool[idx++] = 0;
	boss.patternPool[idx++] = 0;
	boss.patternPool[idx++] = 1;
	boss.patternPool[idx++] = 1;
	boss.patternPool[idx++] = 2;
	boss.patternPool[idx++] = 3;
	boss.patternPool[idx++] = 4;
	boss.patternPool[idx++] = 5;
	boss.patternPool[idx++] = 6;

	if (boss.phase == 2) {
		boss.patternPool[idx++] = 7;
		boss.patternPool[idx++] = 8;
		boss.patternPool[idx++] = 9;
		boss.patternPool[idx++] = 10;
	}
	boss.patternCount = idx;
}
// ステージ１のエネミーの登場用コウモリの関数
static void SpawnIntroBats(IntroBat* bats, const Boss& boss)
{
	float bcx = boss.x + boss.w * 0.5f;
	float bcy = boss.y + boss.h * 0.5f;
	for (int i = 0; i < kMaxIntroBats; i++) {
		bats[i].active = true;
		bats[i].x = bcx + static_cast<float>((rand() % 71) - 35);
		bats[i].y = bcy + static_cast<float>((rand() % 101) - 50);
		float ang = -kPi * 0.5f + static_cast<float>((rand() % 160) - 80) * (kPi / 180.0f);
		float spd = 5.0f + static_cast<float>(rand() % 7);
		bats[i].vx = cosf(ang) * spd;
		bats[i].vy = sinf(ang) * spd - 2.0f;
	}
}

static int PopStage3Pattern(Boss& boss) {
	if (boss.patternCount <= 0) {
		RefillStage3Patterns(boss);
	}
	int idx = rand() % boss.patternCount;
	int chosen = boss.patternPool[idx];
	boss.patternPool[idx] = boss.patternPool[boss.patternCount - 1];
	boss.patternCount--;
	return chosen;
}

static void ResetGame(Player& pl, EBullet* ebullets, Laser* lasers, Boss& boss, float groundY, int stage) {
	isScreenReversex = false;
	isScreenReversey = false;
	isReverseAttackUsed = false;

	// プレイヤーの当たり判定を 36 * 72 に設定
	pl.w = 36.0f;
	pl.h = 72.0f;
	pl.x = 200.0f;
	pl.y = groundY - pl.h;
	pl.vx = pl.vy = 0.0f;
	pl.onGround = true;
	pl.dir = 1;
	pl.hp = kPlayerMaxHp;
	pl.invincible = 0;
	pl.jumpCount = 0;
	pl.dashTimer = 0;
	pl.dashDir = 1;
	pl.dashCooldown = 0;
	pl.airDashLeft = 1;
	pl.parryTimer = 0;
	pl.parryCooldown = 0;
	pl.parryFlash = 0;
	pl.atkTimer = 0;
	pl.atkStep = 0;
	pl.atkAir = false;
	pl.atkHit = false;
	pl.atkHi = pl.atkLo = 0;
	pl.atkDmg = 0;
	pl.comboWindow = 0;
	pl.airComboLeft = 1;
	pl.knockbackTimer = 0;
	pl.knockbackVx = 0.0f;

	for (int i = 0; i < kMaxEBullets; i++) ebullets[i].active = false;
	for (int i = 0; i < kMaxLasers; i++) lasers[i].active = false;

	if (stage == 2) {
		// ステージ3ボスの当たり判定：20 * 40
		boss.w = 20.0f;
		boss.h = 40.0f;
	}
	else if (stage == 0) {
		boss.w = 64.0f;
		boss.h = 96.0f;
	}
	else {
		boss.w = 140.0f;
		boss.h = 100.0f;
	}
	boss.x = 1000.0f;
	boss.y = groundY - boss.h;
	boss.vx = boss.vy = 0.0f;
	boss.type = stage;

	const int bossHpTable[kTotalStages] = { 5000, 6500, 20000 };
	boss.maxHp = bossHpTable[stage];
	boss.hp = boss.maxHp;

	const int bossBreakTable[kTotalStages] = { 2000, 2500, 1500 };
	boss.maxBreakGauge = bossBreakTable[stage];
	boss.breakGauge = boss.maxBreakGauge;
	boss.isBroken = false;
	boss.breakTimer = 0;

	boss.state = 0;
	boss.timer = 60;
	boss.dir = -1;
	boss.flash = 0;

	boss.hidden = false;
	boss.phase = 1;
	boss.patternCount = 0;
	boss.currentPattern = -1;
	boss.subState = 0;
	boss.subTimer = 0;
	boss.targetX = boss.x;
	boss.targetY = boss.y;
	boss.startX = boss.x;
	boss.startY = boss.y;
	boss.angleOffset = 0.0f;
	boss.repeatCount = 0;
	boss.timeStopTimer = 0;
	boss.timeStopPrepTimer = 0;
	boss.flash = 0;
	boss.hitCount = 0;
	boss.repelEffectTimer = 0;
	boss.repelEffectX = 0.0f;
	boss.repelEffectY = 0.0f;
	boss.aimAngle = 0.0f;
	boss.muzzleFlashTimer = 0;
	boss.isDying = false;
	boss.dieTimer = 0;
	if (stage == 2) {
		RefillStage3Patterns(boss);
	}
}

struct TutorialState {
	int step;
	bool isMsgOpen;
	int hitCount;
	int dodgeCount;
	int shotTimer;
};

static void ResetTutorial(Player& pl, EBullet* ebullets, Laser* lasers, Boss& bag, TutorialState& tut, float groundY) {
	ResetGame(pl, ebullets, lasers, bag, groundY, 0);

	// サンドバッグ用のステータス調整
	bag.w = 64.0f;
	bag.h = 64.0f;
	bag.x = 850.0f;
	bag.y = groundY - bag.h;
	bag.maxHp = 2000;
	bag.hp = bag.maxHp;
	bag.maxBreakGauge = 150; // パリィ1回でブレイク
	bag.breakGauge = bag.maxBreakGauge;

	tut.step = 0;
	tut.isMsgOpen = true;
	tut.hitCount = 0;
	tut.dodgeCount = 0;
	tut.shotTimer = 60;
}

static void CancelAttack(Player& pl) {
	pl.atkTimer = 0;
	pl.atkStep = 0;
	pl.atkHit = false;
	pl.comboWindow = 0;
}

static void StartAttack(Player& pl, bool air, int step, int dir) {
	// 攻撃開始時に音を鳴らす
	Novice::PlayAudio(SwingaswordSound, false, 0.7f);
	pl.dir = dir;
	pl.atkAir = air;
	pl.atkStep = step;
	pl.atkHit = false;
	pl.comboWindow = 0;
	if (!air) {
		if (step < 8) {
			if (step == 0 || step == 1 || step == 2) {
				pl.atkTimer = 16;
			}
			else {
				pl.atkTimer = 10;
			}
			pl.atkHi = 11;
			pl.atkLo = 5;
			if (step == 0 || step == 1 || step == 2) {
				pl.atkDmg = 200;
			}
			else {
				pl.atkDmg = 100;
			}
		}
		else {
			pl.atkTimer = 26;
			pl.atkHi = 20;
			pl.atkLo = 6;
			pl.atkDmg = 600;
		}
	}
	else if (step < 4) {
		pl.atkTimer = 14;
		pl.atkHi = 10;
		pl.atkLo = 3;
		pl.atkDmg = 200;
		pl.vy = 0.0f;
	}
	else {
		pl.atkTimer = 24;
		pl.atkHi = 18;
		pl.atkLo = 5;
		pl.atkDmg = 400;
		pl.vy = 0.0f;
	}
}

static void MeleeBox(const Player& pl, float* x, float* y, float* w, float* h) {
	float ov = 0.0f;
	if (!pl.atkAir) {
		if (pl.atkStep < 8) {
			*w = 90.0f;
			*h = pl.h + 10.0f;
			*y = pl.y - 5.0f;
		}
		else {
			*w = 120.0f;
			*h = pl.h + 20.0f;
			*y = pl.y - 10.0f;
			ov = 15.0f;
		}
	}
	else if (pl.atkStep < 4) {
		*w = 80.0f;
		*h = 70.0f;
		*y = pl.y + pl.h * 0.5f - 35.0f;
	}
	else {
		*w = 120.0f;
		*h = 110.0f;
		*y = pl.y + pl.h * 0.5f - 55.0f;
		ov = 10.0f;
	}
	*x = (pl.dir == 1) ? pl.x + pl.w - ov : pl.x - *w + ov;
}

static void HurtPlayer(Player& pl, int hitSound) {
	CancelAttack(pl);
	pl.hp--;
	pl.invincible = 90;
	pl.vy = -10.0f;
	pl.onGround = false;
	Novice::PlayAudio(hitSound, false, 1.0f);
}

int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {
	Novice::Initialize(kWindowTitle, kScreenW, kScreenH);
	Novice::SetWindowMode(kFullscreen);
	GetFont().Create();

	char keys[256] = { 0 };
	char preKeys[256] = { 0 };

	//==================================================
	// 画像読み込み
	//==================================================
	// タイトル画面画像（1280x720）
	int titleScreenTexture = Novice::LoadTexture("./Resources/images/td1_2_titlegamen.png");

	// プレイヤーの左右向きスプライトシート（1コマ 128x92 × 6枚）
	int rightPlayerSheetTexture = Novice::LoadTexture("./Resources/images/td1_2_right_player-Sheet.png");
	int leftPlayerSheetTexture = Novice::LoadTexture("./Resources/images/td1_2_left_player-Sheet.png");
	const int kPlayerFrameWidth = 128;
	const int kPlayerFrameHeight = 92;
	const int kPlayerWalkFrameCount = 4; // 1〜4枚目（index 0〜3）を歩行ループ
	const int kPlayerAnimSpeed = 8;
	int playerWalkAnimFrame = 0;
	int playerWalkAnimTimer = 0;

	// プレイヤーの斬撃スプライトシート（1コマ 90x82 × 5枚）
	int slashSheetTexture = Novice::LoadTexture("./Resources/images/td1_2_slash-Sheet.png");
	const int kSlashFrameWidth = 90;
	const int kSlashFrameHeight = 82;
	const int kSlashFrameCount = 5;

	// ステージ3のボススプライトシート（左右別・1コマ 128x92 × 7枚）
	int boss3LeftSheetTexture = Novice::LoadTexture("./Resources/images/td1_2_boss3-left_Sheet.png");
	int boss3RightSheetTexture = Novice::LoadTexture("./Resources/images/td1_2_boss3-right_Sheet.png");
	int boss3ShadowTexture = Novice::LoadTexture("./Resources/images/stage3shadow.png");
	const int kBoss3FrameWidth = 128;
	const int kBoss3FrameHeight = 92;
	const int kBoss3FrameCount = 7;
	const int kBoss3FloatFrameCount = 4; // 浮遊: 1〜4コマ目（index 0〜3）を一定速度でループ
	const int kBoss3FloatAnimSpeed = 7;
	int boss3FloatAnimFrame = 0;
	int boss3FloatAnimTimer = 0;

	// ステージ3の背景・床テクスチャ
	int stage3BgTexture = Novice::LoadTexture("./Resources/images/td1_2_stage3_bg.png");
	int stage3FloorTexture = Novice::LoadTexture("./Resources/images/td1_2_stage3_yuka.png");

	// ステージ3・フェーズ2の背景赤みタイマー
	int stage3Phase2BgTintTimer = 0;
	const int kStage3Phase2BgTintDuration = 120;

	//メテオ用変数と画像
	int meteorTexture = Novice::LoadTexture("./Resources/images/meteor.png");
	int rareMeteorTexture = Novice::LoadTexture("./Resources/images/rareMeteor.png");
	int caveatTexture = Novice::LoadTexture("./Resources/images/caveat.png");
	int meteorAnimationFrame = 0;
	int meteorAnimationTimer = 0;
	const int kMeteorAnimationSpeed = 5;
	const int kMeteorFrameWidth = 64;
	const int kMeteorFrameHeight = 64;


	//ステージ２用の網￥二メーション用の関数
	const int kStage2FrameWidth = 64;
	const int kStage2FrameHeight = 96;
	const int kStage2FrameCount = 4;
	const int kStage2AnimSpeed = 8;
	int stage2AnimFrame = 0;
	int stage2AnimTimer = 0;


	//チュートリアルのサンドバックリソース
	int punchingBagTexture = Novice::LoadTexture("./Resources/images/punchingBag.png");
	//ポーズ用のリソース
	int pauseTexture = Novice::LoadTexture("./Resources/images/pause.png");
	int pause2Texture = Novice::LoadTexture("./Resources/images/pause2.png");
	int operatingInstructionsTexture = Novice::LoadTexture("./Resources/images/operatingInstructions.png");
	int operatingInstructionscontrollerTexture = Novice::LoadTexture("./Resources/images/operatingInstructionscontroller.png");
	//==================================================
	//ステージ１のエネミー
	//==================================================
	int jesseConsecutiveAttacksLeftTexture = Novice::LoadTexture("./Resources/images/jesseConsecutive attacksLeft.png");
	int jesseConsecutiveattacksRightTexture = Novice::LoadTexture("./Resources/images/jesseConsecutive attacksRight.png");
	int jesseWalkLeftTexture = Novice::LoadTexture("./Resources/images/jesseWalkLeft.png");
	int jesseWalkRightTexture = Novice::LoadTexture("./Resources/images/jesseWalkRight.png");
	int jesseChargeAttackLeftTexture = Novice::LoadTexture("./Resources/images/jesseChargeAttackLeft.png");
	int jesseChargeAttackRightTexture = Novice::LoadTexture("./Resources/images/jesseChargeAttackRight.png");
	int jesseBreakLeftTexture = Novice::LoadTexture("./Resources/images/jesseBreakLeft.png");
	int jesseBreakRightTexture = Novice::LoadTexture("./Resources/images/jesseBreakRight.png");
	int jesseblowoffLeftTexture = Novice::LoadTexture("./Resources/images/jesseblowoffLeft.png");
	int jesseblowoffRightTexture = Novice::LoadTexture("./Resources/images/jesseblowoffRight.png");
	int jessegottakendownLeftTexture = Novice::LoadTexture("./Resources/images/jessegottakendownLeft.png");
	int jessegottakendownRightTexture = Novice::LoadTexture("./Resources/images/jessegottakendownRight.png");
	int jesseshadowTexture = Novice::LoadTexture("./Resources/images/jesseshadow.png");
	int scaffoldTexture = Novice::LoadTexture("./Resources/images/scaffold.png");
	int backGroundTexture = Novice::LoadTexture("./Resources/images/background.png");
	int groundTexture = Novice::LoadTexture("./Resources/images/ground.png");
	int batTexture = Novice::LoadTexture("./Resources/images/bat.png");

	//==================================================
	//ステージ2のエネミー
	//==================================================
	int stage2bossLwork = Novice::LoadTexture("./Resources/images/enemy2Lwork.png");
	int stage2bossRwork = Novice::LoadTexture("./Resources/images/enemy2Rwork.png");
	int stage2bossLatteck = Novice::LoadTexture("./Resources/images/TDenemy Lattack.png");
	int  stage2bossRatteck = Novice::LoadTexture("./Resources/images/TDenemy Rattack.png");
	///チャージ兼リバース攻撃待機
	int stage2bosschange = Novice::LoadTexture("./Resources/images/enemy2change.png");

	///エネミー２リバース後
	int stage2bossReversedLwork = Novice::LoadTexture("./Resources/images/enemy2reversLwork.png");
	int stage2bossReversedRwork = Novice::LoadTexture("./Resources/images/enemy2revarsRwork.png");
	int  stage2bossReversedatteck = Novice::LoadTexture("./Resources/images/TD enemy cangeattack.png");

	//始末したときのあれ(リバース時）
	int stage2reversLbossDeath = Novice::LoadTexture("./Resources/images/TDenemy2det.png");
	int stage2reversRbossDeath = Novice::LoadTexture("./Resources/images/TDenemy2Rdet.png");
	//通常時の
	int  stage2bossDeath = Novice::LoadTexture("./Resources/images/TDenemy1dowmn.png");

	//影
	int stage2shadw = Novice::LoadTexture("./Resources/images/shadw2.png");

	//拝啓
	int stage2back = Novice::LoadTexture("./Resources/images/TDstage2haikei.png");

	//ぶレイク時
	//int  stage2bossBreak = Novice::LoadTexture("./Resources/images/enemy1break.png");

	//=================================================
	// BGM
	// =================================================
	int titleBgmSound = Novice::LoadAudio("./Resources/bgm/title.WAV");
	int tutorialBgmSound = Novice::LoadAudio("./Resources/bgm/tutorial.MP3");
	int stageSelectBgmSound = Novice::LoadAudio("./Resources/bgm/stageSelect.WAV");
	int jesseBgmSound = Novice::LoadAudio("./Resources/bgm/stage1.MP3");
	int stage2BgmSound = Novice::LoadAudio("./Resources/sound/Boss-battle.mp3");
	int stage3BgmSound = Novice::LoadAudio("./Resources/sound/Two-Sides-of-the-Truth.mp3");

	int jesseBgmHandle = -1;
	int stage2BgmHandle = -1;
	int stage3BgmHandle = -1;
	int stageSelectBgmHandle = -1;
	int titleBgmHandle = -1;
	int tutorialBgmHandle = -1;
	//=================================================
	// 効果音
	// =================================================
	//プレイヤー
	int lightSound = Novice::LoadAudio("./Resources/sound/lightSound.MP3");
	int heavySound = Novice::LoadAudio("./Resources/sound/heavySound.MP3");
	int parrySound = Novice::LoadAudio("./Resources/sound/parrySound.MP3");
	int hitSound = Novice::LoadAudio("./Resources/sound/hitSound.MP3");
	int jumpSound = Novice::LoadAudio("./Resources/sound/jump.MP3");
	int playerDeathSound = Novice::LoadAudio("./Resources/sound/playerDeath.MP3");
	SwingaswordSound = Novice::LoadAudio("./Resources/sound/Swingasword.MP3");
	ParrytriggeredSound = Novice::LoadAudio("./Resources/sound/Parrytriggered.MP3");
	dashSound = Novice::LoadAudio("./Resources/sound/dash.MP3");

	int lightHandle = -1;
	int heavyHandle = -1;
	int parryHandle = -1;
	int playerDeathHandle = -1;
	int jumpHandle = -1;

	//システム
	int confirmationSound = Novice::LoadAudio("./Resources/sound/Confirmation.MP3");
	int cursorMovementSound = Novice::LoadAudio("./Resources/sound/cursorMovement.MP3");
	int clearSound = Novice::LoadAudio("./Resources/sound/clear.MP3");
	int gameOverSound = Novice::LoadAudio("./Resources/sound/gameOver.MP3");

	int confirmationHandle = -1;
	int cursorMovementHandle = -1;
	int clearHandle = -1;
	int gameOverHandle = -1;

	//ステージ１のエネミー
	int jesseToTakeastnceSound = Novice::LoadAudio("./Resources/sound/Totakeastance.MP3");
	int jesseshotSound = Novice::LoadAudio("./Resources/sound/shot.MP3");
	int jesseBreakSound = Novice::LoadAudio("./Resources/sound/break.MP3");
	int jesseBlowoffSound = Novice::LoadAudio("./Resources/sound/blowoff.MP3");
	int jesseMeteorSound = Novice::LoadAudio("./Resources/sound/meteor.MP3");
	int jesseChargeSound = Novice::LoadAudio("./Resources/sound/meteorCharge.MP3");
	int batSound = Novice::LoadAudio("./Resources/sound/bat.MP3");
	int parryHitSound = Novice::LoadAudio("./Resources/sound/parryHit.MP3");
	int jesseShootDownSound = Novice::LoadAudio("./Resources/sound/jesseShootDown.MP3");
	int jesseDownSound = Novice::LoadAudio("./Resources/sound/jesseDown.MP3");

	//ステージ3効果音
	int beamSound = Novice::LoadAudio("./Resources/sound/beam.mp3");
	int clock1Sound = Novice::LoadAudio("./Resources/sound/clock_1.mp3");
	int clock2Sound = Novice::LoadAudio("./Resources/sound/clock_2.mp3");
	int freeze08Sound = Novice::LoadAudio("./Resources/sound/freeze08.mp3");

	int jesseToTakeastnceHandle = -1;
	int jesseshotHandle = -1;
	int jesseBreakHandle = -1;
	int jesseBlowoffHandle = -1;
	int jesseMeteorHandle = -1;
	int jesseChargeHandle = -1;
	int batHandle = -1;
	int parryHitHandle = -1;
	int jesseShootDownHandle = -1;
	int jesseDownHandle = -1;

	//ステージ１のエネミーのアニメーション用変数
	const int kJesseFrameWidth = 64;
	const int kJesseFrameHeight = 96;
	const int kJesseFrameCount = 4;
	const int kJesseAnimSpeed = 8;
	int jesseAnimFrame = 0;
	int jesseAnimTimer = 0;
	//コウモリのアニメーション用変数
	const int kBatFrameWidth = 32;
	const int kBatFrameHeight = 32;
	const int kBatFrameCount = 4;
	const int kBatAnimSpeed = 4;
	int batAnimFrame = 0;
	int batAnimTimer = 0;

	IntroBat introBats[kMaxIntroBats] = {};
	IntroParticle introParticles[kMaxIntroParticles] = {};
	int introRingTimer = 0;

	srand(static_cast<unsigned int>(time(nullptr)));

	Platform platforms[kPlatformNum] = {
		{0.0f, 640.0f, 1280.0f}, // 地面
		{120.0f, 500.0f, 260.0f},
		{900.0f, 500.0f, 260.0f},
		{510.0f, 370.0f, 260.0f},
	};
	const float groundY = platforms[0].y;

	Player player;
	EBullet ebullets[kMaxEBullets];
	Laser lasers[kMaxLasers];
	Boss boss;
	DamagePopup popups[kMaxDamagePopups] = {};
	int selectedStage = 0;
	int currentStage = 0;
	int bestFrames[kTotalStages] = { 0, 0, 0 };

	ResetGame(player, ebullets, lasers, boss, groundY, selectedStage);

	Scene scene = kTitle;
	int introTimer = 0;
	int shake = 0;
	int hitStopTimer = 0;
	int playFrames = 0;
	int frame = 0;
	// チュートリアル用変数
	TutorialState tut = {};

	//暗転演出用の変数
	bool isStageStarting = false;
	bool isReturningToStageSelection = false;
	bool isTutorialStarting = false;
	bool isTutorialEnding = false;
	int fadeAlpha = 0;
	const int kFadeSpeed = 10;
	int stageSelectAnimTimer = 0;
	int clearBannerTimer = 0;
	bool isVictoryTransition = false;


	// ポーズ管理用変数
	bool isPaused = false;
	int pauseMenuState = 0;
	int pauseCursor = 0;
	int pause2Cursor = 0;
	int instructionDevice = 0;

	// ゲームオーバー演出用変数
	bool isGameOverTransition = false;
	int gameOverTimer = 0;
	DeathParticle deathParticles[kMaxDeathParticles] = {};

	while (Novice::ProcessMessage() == 0) {
		Novice::BeginFrame();

		memcpy(preKeys, keys, 256);
		Novice::GetHitKeyStateAll(keys);

		// ==================================================
		// Xboxコントローラー入力取得（0番コントローラー）
		// ==================================================
		int padLx = 0, padLy = 0;
		Novice::GetAnalogInputLeft(0, &padLx, &padLy);
		const int kDeadZone = 8000; // スティックの遊び（デッドゾーン）

		bool padLeftHeld = (padLx < -kDeadZone) || Novice::IsPressButton(0, kPadButton2);
		bool padRightHeld = (padLx > kDeadZone) || Novice::IsPressButton(0, kPadButton3);

		// トリガー判定用（スティック倒しっぱなしでの連続移動防止）
		static bool prePadLeft = false, prePadRight = false;
		bool padLeftTrig = padLeftHeld && !prePadLeft;
		bool padRightTrig = padRightHeld && !prePadRight;
		prePadLeft = padLeftHeld;
		prePadRight = padRightHeld;

		bool padUpTrig = Novice::IsTriggerButton(0, kPadButton0) || (padLy < -16000);
		bool padDownTrig = Novice::IsTriggerButton(0, kPadButton1) || (padLy > 16000);

		bool padJumpTrig = Novice::IsTriggerButton(0, kPadButton10); // Aボタン
		bool padJumpHeld = Novice::IsPressButton(0, kPadButton10);   // Aボタン長押し
		bool padAtkTrig = Novice::IsTriggerButton(0, kPadButton12); // Xボタン
		bool padDashTrig = Novice::IsTriggerButton(0, kPadButton11); // Bボタン
		bool padParryTrig = Novice::IsTriggerButton(0, kPadButton8) || Novice::IsTriggerButton(0, kPadButton9); // LB / RB
		bool padPauseTrig = Novice::IsTriggerButton(0, kPadButton4);  // STARTボタン
		bool padBackTrig = Novice::IsTriggerButton(0, kPadButton5) || Novice::IsTriggerButton(0, kPadButton11); // BACK / Bボタン

		frame++;

		int activePlatformNum = (currentStage == 2) ? 1 : kPlatformNum;

		bool pressStart = (preKeys[DIK_SPACE] == 0 && keys[DIK_SPACE] != 0) ||
			(preKeys[DIK_RETURN] == 0 && keys[DIK_RETURN] != 0) ||
			padJumpTrig;
		if (scene == kTitle) {
			// タイトル画面のフェードイン（暗転中以外）
			if (!isTutorialStarting && fadeAlpha > 0) {
				fadeAlpha -= kFadeSpeed;
				if (fadeAlpha < 0) fadeAlpha = 0;
			}
			// タイトルBGM再生（未再生ならループ再生）
			if (!Novice::IsPlayingAudio(titleBgmHandle)) {
				titleBgmHandle = Novice::PlayAudio(titleBgmSound, true, 0.5f);
			}
			// 他シーンのBGMが鳴っていたら止める
			if (Novice::IsPlayingAudio(stageSelectBgmHandle)) {
				Novice::StopAudio(stageSelectBgmHandle);
			}

			// スタート受付（暗転中以外）
			if (!isTutorialStarting) {
				if (pressStart) {
					confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
					isTutorialStarting = true;
				}
			}
			else {
				// 徐々に暗くして、真っ暗になったらチュートリアルへ
				fadeAlpha += kFadeSpeed;
				if (fadeAlpha >= 255) {
					fadeAlpha = 255;
					isTutorialStarting = false;

					if (Novice::IsPlayingAudio(titleBgmHandle)) {
						Novice::StopAudio(titleBgmHandle);
					}
					currentStage = 0;
					introTimer = 0;
					playFrames = 0;
					shake = 0;
					hitStopTimer = 0;
					gShakeX = 0;
					gShakeY = 0;
					isPaused = false;
					isTutorialEnding = false;
					stage3Phase2BgTintTimer = 0;
					for (int i = 0; i < kMaxIntroBats; i++) introBats[i].active = false;

					ResetTutorial(player, ebullets, lasers, boss, tut, groundY);
					for (int i = 0; i < kMaxDamagePopups; i++) popups[i].timer = 0;
					scene = kTutorial;
				}
			}
		}
		else if (scene == kStageSelect)
		{
			// ステージセレクトBGM再生（未再生ならループ再生）
			if (!Novice::IsPlayingAudio(stageSelectBgmHandle)) {
				stageSelectBgmHandle = Novice::PlayAudio(stageSelectBgmSound, true, 0.5f);
			}

			// 降りてくる演出タイマーを進める
			stageSelectAnimTimer++;

			// 暗転中ではないとき
			if (!isStageStarting && !isReturningToStageSelection) {
				// 遷移直後のフェードイン
				if (fadeAlpha > 0) {
					fadeAlpha -= kFadeSpeed;
					if (fadeAlpha < 0) fadeAlpha = 0;
				}

				// 降りてくる演出が終わってから操作受付（約0.5秒後）
				if (stageSelectAnimTimer >= 30) {
					if ((preKeys[DIK_A] == 0 && keys[DIK_A] != 0) || (preKeys[DIK_LEFT] == 0 && keys[DIK_LEFT] != 0) || padLeftTrig) {
						selectedStage = (selectedStage - 1 + kTotalStages) % kTotalStages;
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
					}
					if ((preKeys[DIK_D] == 0 && keys[DIK_D] != 0) || (preKeys[DIK_RIGHT] == 0 && keys[DIK_RIGHT] != 0) || padRightTrig) {
						selectedStage = (selectedStage + 1) % kTotalStages;
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
					}
					if (pressStart) {
						confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
						isStageStarting = true; // すぐにkPlayへ行かず、暗転フラグを立てる
					}
					if ((preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) || padBackTrig) {
						confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
						isReturningToStageSelection = true;
					}
				}
			}
			else if (isReturningToStageSelection)
			{
				// タイトルへ戻る暗転処理
				fadeAlpha += kFadeSpeed;
				if (fadeAlpha >= 255) {
					fadeAlpha = 255;
					isReturningToStageSelection = false;
					if (Novice::IsPlayingAudio(stageSelectBgmHandle)) {
						Novice::StopAudio(stageSelectBgmHandle);
					}
					scene = kTitle;
				}
			}
			else
			{
				// 画面を徐々に暗くする
				fadeAlpha += kFadeSpeed;
				if (fadeAlpha >= 255) {
					fadeAlpha = 255;
					isStageStarting = false;

					// 完全に真っ暗になってからBGM停止・初期化・プレイ画面へ切り替え
					if (Novice::IsPlayingAudio(stageSelectBgmHandle)) {
						Novice::StopAudio(stageSelectBgmHandle);
					}
					if (Novice::IsPlayingAudio(jesseBgmHandle))
					{
						Novice::StopAudio(jesseBgmHandle);
					}
					if (Novice::IsPlayingAudio(stage2BgmHandle))
					{
						Novice::StopAudio(stage2BgmHandle);
					}
					if (Novice::IsPlayingAudio(stage3BgmHandle))
					{
						Novice::StopAudio(stage3BgmHandle);
					}
					currentStage = selectedStage;
					ResetGame(player, ebullets, lasers, boss, groundY, currentStage);
					boss3FloatAnimFrame = 0;
					boss3FloatAnimTimer = 0;
					stage3Phase2BgTintTimer = 0;
					introRingTimer = 0;
					for (int i = 0; i < kMaxIntroParticles; i++) introParticles[i].timer = 0;
					for (int i = 0; i < kMaxDamagePopups; i++) popups[i].timer = 0;

					if (currentStage == 0) {
						introTimer = kIntroFrames;
						SpawnIntroBats(introBats, boss);
					}
					else if (currentStage == 1) {
						introTimer = kIntroFrames;
						for (int i = 0; i < kMaxIntroBats; i++) introBats[i].active = false;
						if (!Novice::IsPlayingAudio(stage2BgmHandle)) {
							stage2BgmHandle = Novice::PlayAudio(stage2BgmSound, true, 0.5f);
						}
					}
					else if (currentStage == 2) {
						introTimer = 150;
						boss.y = -140.0f;
						for (int i = 0; i < kMaxIntroBats; i++) introBats[i].active = false;
						if (!Novice::IsPlayingAudio(stage3BgmHandle)) {
							stage3BgmHandle = Novice::PlayAudio(stage3BgmSound, true, 0.5f);
						}
					}
					else {
						introTimer = kIntroFrames;
						for (int i = 0; i < kMaxIntroBats; i++) introBats[i].active = false;
					}

					playFrames = 0;
					shake = 0;
					hitStopTimer = 0;
					gShakeX = 0;
					gShakeY = 0;
					isPaused = false;
					pauseCursor = 0;
					clearBannerTimer = 0;
					isVictoryTransition = false;
					isGameOverTransition = false;
					gameOverTimer = 0;
					scene = kPlay;
				}
			}
		}
		else if (scene == kGameOver || scene == kVictory)
		{
			if (Novice::IsPlayingAudio(jesseBgmHandle))
			{
				Novice::StopAudio(jesseBgmHandle);
			}
			if (Novice::IsPlayingAudio(stage2BgmHandle))
			{
				Novice::StopAudio(stage2BgmHandle);
			}
			if (Novice::IsPlayingAudio(stage3BgmHandle))
			{
				Novice::StopAudio(stage3BgmHandle);
			}
			shake = 0;
			gShakeX = 0;
			gShakeY = 0;
			stage3Phase2BgTintTimer = 0;

			if (!isReturningToStageSelection) {
				// 画面遷移直後のフェードイン
				if (fadeAlpha > 0) {
					fadeAlpha -= kFadeSpeed;
					if (fadeAlpha < 0) fadeAlpha = 0;
				}
				if (pressStart) {
					// 決定したときの音
					confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
					isReturningToStageSelection = true; // 暗転開始
				}
			}
			else {
				// 徐々に暗くして、真っ暗になったらステージ選択へ遷移
				fadeAlpha += kFadeSpeed;
				if (fadeAlpha >= 255) {
					fadeAlpha = 255;
					isReturningToStageSelection = false;
					//リザルト用SEが鳴っていたら止める
					if (Novice::IsPlayingAudio(clearHandle)) Novice::StopAudio(clearHandle);
					if (Novice::IsPlayingAudio(gameOverHandle)) Novice::StopAudio(gameOverHandle);
					stageSelectAnimTimer = 0;
					scene = kStageSelect;
				}
			}
		}
		else if (scene == kPlay)
		{
			// クリア後の暗転遷移処理
			if (isVictoryTransition)
			{
				fadeAlpha += kFadeSpeed;
				if (fadeAlpha >= 255)
				{
					fadeAlpha = 255;
					isVictoryTransition = false;
					clearBannerTimer = 0;
					shake = 0;
					gShakeX = 0;
					gShakeY = 0;
					stage3Phase2BgTintTimer = 0;
					isScreenReversex = false;
					isScreenReversey = false;
					isReverseAttackUsed = false;
					//クリアSE再生
					clearHandle = Novice::PlayAudio(clearSound, false, 1.0f);
					scene = kVictory;
				}
			}
			// 敗北後の演出＆暗転遷移処理
			else if (isGameOverTransition) {
				gameOverTimer++;
				if (shake > 0) shake--;

				//パーティクルを飛ばす
				if (gameOverTimer > 15) {
					for (int i = 0; i < kMaxDeathParticles; i++) {
						deathParticles[i].x += deathParticles[i].vx;
						deathParticles[i].y += deathParticles[i].vy;
						deathParticles[i].vx *= 0.96f;
						deathParticles[i].vy *= 0.96f;
					}
				}
				if (gameOverTimer >= 50) {
					fadeAlpha += kFadeSpeed;
					if (fadeAlpha >= 255) {
						fadeAlpha = 255;
						isGameOverTransition = false;
						gameOverTimer = 0;
						shake = 0;
						gShakeX = 0;
						gShakeY = 0;
						stage3Phase2BgTintTimer = 0;
						isScreenReversex = false;
						isScreenReversey = false;
						isReverseAttackUsed = false;
						//ゲームオーバーSE再生
						gameOverHandle = Novice::PlayAudio(gameOverSound, false, 1.0f);
						scene = kGameOver;
					}
				}
			}
			//暗転開始中なら画面を暗くし、真っ暗になったらステージ選択へ遷移
			else if (isReturningToStageSelection) {
				fadeAlpha += kFadeSpeed;
				if (fadeAlpha >= 255) {
					fadeAlpha = 255;
					isReturningToStageSelection = false;

					if (Novice::IsPlayingAudio(jesseBgmHandle)) Novice::StopAudio(jesseBgmHandle);
					if (Novice::IsPlayingAudio(stage2BgmHandle)) Novice::StopAudio(stage2BgmHandle);
					if (Novice::IsPlayingAudio(stage3BgmHandle)) Novice::StopAudio(stage3BgmHandle);
					if (Novice::IsPlayingAudio(batHandle)) Novice::StopAudio(batHandle);
					if (Novice::IsPlayingAudio(jesseChargeHandle)) Novice::StopAudio(jesseChargeHandle);

					isPaused = false;
					isStageStarting = false;
					shake = 0;
					gShakeX = 0;
					gShakeY = 0;
					hitStopTimer = 0;
					stage3Phase2BgTintTimer = 0;
					isScreenReversex = false;
					isScreenReversey = false;
					isReverseAttackUsed = false;
					stageSelectAnimTimer = 0;
					scene = kStageSelect;
				}
			}
			else if (!isVictoryTransition) {
				if (fadeAlpha > 0) {
					fadeAlpha -= kFadeSpeed;
					if (fadeAlpha < 0) fadeAlpha = 0;
				}

				// ポーズ画面の開閉と操作
				if (isPaused && pauseMenuState == 2) {
					// 操作説明画像表示中（A / SPACE / ESC / B / BACKSPACE で pause2 に戻る）
					if ((preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) ||
						(preKeys[DIK_BACKSPACE] == 0 && keys[DIK_BACKSPACE] != 0) ||
						padBackTrig ||
						pressStart) {
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
						pauseMenuState = 1;
					}
				}
				else if (isPaused && pauseMenuState == 1) {
					// デバイス選択中（pause2.png：0=コントローラー, 1=キーボード, 2=キャンセル）
					if ((preKeys[DIK_W] == 0 && keys[DIK_W] != 0) || (preKeys[DIK_UP] == 0 && keys[DIK_UP] != 0) || padUpTrig) {
						pause2Cursor = (pause2Cursor - 1 + 3) % 3;
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
					}
					if ((preKeys[DIK_S] == 0 && keys[DIK_S] != 0) || (preKeys[DIK_DOWN] == 0 && keys[DIK_DOWN] != 0) || padDownTrig) {
						pause2Cursor = (pause2Cursor + 1) % 3;
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
					}
					if ((preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) || padBackTrig) {
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
						pauseMenuState = 0;
					}
					else if (pressStart) {
						confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
						if (pause2Cursor == 0) {
							// コントローラー操作説明へ
							instructionDevice = 0;
							pauseMenuState = 2;
						}
						else if (pause2Cursor == 1) {
							// キーボード操作説明へ
							instructionDevice = 1;
							pauseMenuState = 2;
						}
						else if (pause2Cursor == 2) {
							// キャンセル（最初のポーズ画面へ戻る）
							pauseMenuState = 0;
						}
					}
				}
				else if ((preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) || padPauseTrig) {
					cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
					isPaused = !isPaused;
					pauseMenuState = 0;
					pauseCursor = 0;
					pause2Cursor = 0;
				}
				else if (isPaused && pauseMenuState == 0)
				{
					// メインポーズ画面（pause.png）
					if ((preKeys[DIK_W] == 0 && keys[DIK_W] != 0) || (preKeys[DIK_UP] == 0 && keys[DIK_UP] != 0) || padUpTrig) {
						pauseCursor = (pauseCursor - 1 + 3) % 3;
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
					}
					if ((preKeys[DIK_S] == 0 && keys[DIK_S] != 0) || (preKeys[DIK_DOWN] == 0 && keys[DIK_DOWN] != 0) || padDownTrig) {
						pauseCursor = (pauseCursor + 1) % 3;
						cursorMovementHandle = Novice::PlayAudio(cursorMovementSound, false, 0.8f);
					}

					if (pressStart) {
						confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
						if (pauseCursor == 0) {
							// ゲームに戻る
							isPaused = false;
						}
						else if (pauseCursor == 1) {
							// ソウサセツメイ → デバイス選択（pause2.png）へ
							pause2Cursor = 0;
							pauseMenuState = 1;
						}
						else if (pauseCursor == 2) {
							// ステージ選択へ戻る
							isReturningToStageSelection = true;
						}
					}
				}
				else if (hitStopTimer > 0)
				{
					hitStopTimer--;
				}
				else
				{
					bool isTimeStopped = (boss.type == 2 && boss.timeStopTimer > 0) || (introTimer > 0);
					if (!isTimeStopped)
					{
						player.vx = 0.0f;
						if (keys[DIK_A] || padLeftHeld)
						{
							player.vx = -kMoveSpeed;
							player.dir = -1;
							if (isScreenReversex)
							{
								player.vx = kMoveSpeed;
								player.dir = 1;
							}
						}
						if (keys[DIK_D] || padRightHeld)
						{
							player.vx = kMoveSpeed;
							player.dir = 1;
							if (isScreenReversex)
							{
								player.vx = -kMoveSpeed;
								player.dir = -1;
							}
						}

						bool jumpTrigger = (preKeys[DIK_W] == 0 && keys[DIK_W] != 0) || (preKeys[DIK_SPACE] == 0 && keys[DIK_SPACE] != 0) || padJumpTrig;
						bool jumpHeld = (keys[DIK_W] != 0) || (keys[DIK_SPACE] != 0) || padJumpHeld;

						if (player.dashCooldown > 0) player.dashCooldown--;
						if (player.parryCooldown > 0) player.parryCooldown--;
						if (player.parryTimer > 0) player.parryTimer--;
						if (player.parryFlash > 0) player.parryFlash--;

						if (jumpTrigger && player.dashTimer == 0) {
							if (player.onGround) {
								CancelAttack(player);
								player.vy = kJumpPower;
								player.onGround = false;
								player.jumpCount = 1;
								//1段目ジャンプ効果音再生
								jumpHandle = Novice::PlayAudio(jumpSound, false, 0.5f);
							}
							else if (player.jumpCount < 2) {
								CancelAttack(player);
								player.vy = kJumpPower * 0.9f;
								player.jumpCount = 2;
								//2段目ジャンプ効果音再生
								jumpHandle = Novice::PlayAudio(jumpSound, false, 0.5f);
							}
						}

						if (!player.onGround && player.vy < 0.0f && !jumpHeld) {
							player.vy += 1.2f;
						}

						// ダッシュ
						bool dashTrigger = (preKeys[DIK_LSHIFT] == 0 && keys[DIK_LSHIFT] != 0) || padDashTrig;
						if (dashTrigger && player.dashTimer == 0 && player.dashCooldown == 0 && player.parryTimer == 0 && (player.onGround || player.airDashLeft > 0)) {
							// ダッシュ音再生
							Novice::PlayAudio(dashSound, false, 0.8f);
							CancelAttack(player);
							player.dashTimer = 10;
							player.dashCooldown = 35;
							int d = player.dir;
							if (keys[DIK_A] || padLeftHeld)  d = isScreenReversex ? 1 : -1;
							if (keys[DIK_D] || padRightHeld) d = isScreenReversex ? -1 : 1;
							player.dashDir = d;
							player.dir = d;
							if (!player.onGround) player.airDashLeft--;
						}

						if ((Novice::IsTriggerMouse(1) || padParryTrig) && player.parryCooldown == 0 && player.dashTimer == 0) {
							// パリィ音再生
							Novice::PlayAudio(ParrytriggeredSound, false, 0.5f);
							CancelAttack(player);
							player.parryTimer = 12;
							player.parryCooldown = 45;
						}

						// 近接攻撃
						if ((Novice::IsTriggerMouse(0) || padAtkTrig) && player.dashTimer == 0 && player.parryTimer == 0 && !boss.isDying) {
							int adir = player.dir;
							if (keys[DIK_A] || padLeftHeld) {
								adir = -1;
							}
							if (isScreenReversex) {
								adir *= -1;
							}
							else if (keys[DIK_D] || padRightHeld) {
								adir = 1;
							}
							if (isScreenReversex) {
								adir *= -1;
							}
							else {
								adir = (boss.x + boss.w * 0.5f > player.x + player.w * 0.5f) ? 1 : -1;
							}
							if (isScreenReversex) {
								adir *= -1;
							}
							bool canNext = player.atkHit && player.atkStep > 0 &&
								((!player.atkAir && player.atkStep < 8) || (player.atkAir && player.atkStep < 4)) &&
								(player.atkTimer <= 6 || player.comboWindow > 0);

							if (canNext) {
								StartAttack(player, player.atkAir, player.atkStep + 1, adir);
							}
							else if (player.atkTimer == 0 && player.comboWindow == 0) {
								if (player.onGround) {
									StartAttack(player, false, 1, adir);
								}
								else if (player.airComboLeft > 0) {
									player.airComboLeft--;
									StartAttack(player, true, 1, adir);
								}
							}
						}

						if (player.atkTimer > 0) {
							player.atkTimer--;
							if (player.atkTimer == 0) {
								if (player.atkAir && player.atkHit && player.atkStep < 4) {
									player.comboWindow = 22;
								}
								else if (!player.atkAir && player.atkHit && player.atkStep < 8) {
									player.comboWindow = 22;
								}
								else {
									player.atkStep = 0;
								}
							}
						}
						else if (player.comboWindow > 0) {
							player.comboWindow--;
							if (player.comboWindow == 0) player.atkStep = 0;
						}

						bool hover = false;
						if (player.atkTimer > 0) {
							if (!player.atkAir) {
								player.vx = 0.0f;
							}
							else {
								player.vx *= 0.4f;
								hover = true;
							}
						}
						else if (player.comboWindow > 0) {
							player.vx *= 0.4f;
							hover = true;
						}

						bool dashing = player.dashTimer > 0;
						if (player.knockbackTimer > 0) {
							player.vx = player.knockbackVx;
							player.knockbackVx *= 0.92f;
							player.knockbackTimer--;
						}
						else if (dashing) {
							player.vx = player.dashDir * 18.0f;
							player.vy = 0.0f;
							player.dashTimer--;
						}
						else if (hover) {
							player.vy = 0.0f;
						}
						player.x += player.vx;
						player.x = Clamp(player.x, 0.0f, kScreenW - player.w);

						float prevBottom = player.y + player.h;
						if (!dashing && !hover) player.vy += kGravity;
						if (player.vy > kMaxFall) player.vy = kMaxFall;
						player.y += player.vy;
						player.onGround = false;

						float landY;
						if (player.vy >= 0.0f && LandOnPlatform(platforms, activePlatformNum, player.x, player.w, prevBottom, player.y + player.h, &landY)) {
							player.y = landY - player.h;
							player.vy = 0.0f;
							player.onGround = true;
							player.jumpCount = 0;
							player.airDashLeft = 1;
							player.airComboLeft = 1;
							if (player.atkAir) CancelAttack(player);
						}
						if (!player.onGround && player.jumpCount == 0) player.jumpCount = 1;

						if (player.invincible > 0) player.invincible--;
					}

					if (boss.flash > 0) boss.flash--;
					if (introRingTimer > 0) introRingTimer--;
					for (int i = 0; i < kMaxIntroParticles; i++)
					{
						if (introParticles[i].timer > 0) {
							introParticles[i].x += introParticles[i].vx;
							introParticles[i].y += introParticles[i].vy;
							introParticles[i].vx *= 0.94f;
							introParticles[i].vy *= 0.94f;
							introParticles[i].timer--;
						}
					}
					if (shake > 0) shake--;
					if (stage3Phase2BgTintTimer > 0) stage3Phase2BgTintTimer--;
					//ボス撃破後はタイマーを止める
					if (!isTimeStopped && boss.hp > 0 && !boss.isDying && clearBannerTimer == 0) {
						playFrames++;
					}
					for (int i = 0; i < kMaxDamagePopups; i++) {
						if (popups[i].timer > 0) popups[i].timer--;
					}

					if (!isTimeStopped && player.atkTimer > 0 && player.atkTimer <= player.atkHi && player.atkTimer >= player.atkLo) {
						float ax, ay, aw, ah;
						MeleeBox(player, &ax, &ay, &aw, &ah);

						if (introTimer == 0 && !boss.hidden && !boss.isDying && !player.atkHit && HitBox(ax, ay, aw, ah, boss.x, boss.y, boss.w, boss.h)) {
							bool finisher = (!player.atkAir && player.atkStep == 8) || (player.atkAir && player.atkStep == 4);
							player.atkHit = true;
							int dmg = player.atkDmg;
							if (boss.isBroken)
							{
								dmg = static_cast<int>(player.atkDmg * 1.5f);
								heavyHandle = Novice::PlayAudio(heavySound, false, 0.7f);
							}
							else if (boss.type == 0)
							{
								dmg = player.atkDmg / 10;
								lightHandle = Novice::PlayAudio(lightSound, false, 0.7f);
							}
							else if (boss.type == 2) {
								dmg = player.atkDmg / 3;
								lightHandle = Novice::PlayAudio(lightSound, false, 0.7f);
							}
							else {
								lightHandle = Novice::PlayAudio(lightSound, false, 0.7f);
							}
							boss.hp -= dmg;
							SpawnDamagePopup(popups, boss, dmg, boss.isBroken);

							if (boss.type == 0 && !boss.isBroken) {
								boss.hitCount++;
								if (boss.hitCount >= 10) {
									boss.hitCount = 0;
									CancelAttack(player);

									float pushDir = (player.x + player.w * 0.5f < boss.x + boss.w * 0.5f) ? -1.0f : 1.0f;
									player.knockbackTimer = 25;
									player.knockbackVx = pushDir * 80.0f;
									player.vy = -12.0f;
									player.onGround = false;
									player.invincible = 45;
									shake = 16;
									boss.repelEffectTimer = 25;
									boss.repelEffectX = boss.x + boss.w * 0.5f;
									boss.repelEffectY = boss.y + boss.h * 0.5f;
									jesseAnimFrame = 0;
									jesseAnimTimer = 0;
									jesseBlowoffHandle = Novice::PlayAudio(jesseBlowoffSound, false, 0.7f);
								}
							}

							boss.flash = 6;
							shake = finisher ? 16 : 6;
							if (player.invincible < 15) player.invincible = 15;

							if (boss.type != 2 && !(boss.type == 0 && boss.isBroken))
							{
								float knock = finisher ? 60.0f : (!player.atkAir ? 20.0f : 6.0f);
								boss.x = Clamp(boss.x + player.dir * knock, 0.0f, kScreenW - boss.w);
							}
						}

						for (int i = 0; i < kMaxEBullets; i++) {
							EBullet& eb = ebullets[i];
							if (!eb.active || eb.wave || eb.reflected || eb.unparryable) continue;
							if (HitBox(ax, ay, aw, ah, eb.x - eb.r, eb.y - eb.r, eb.r * 2.0f, eb.r * 2.0f)) {
								eb.active = false;
							}
						}
					}
					if (introTimer > 0)
					{
						introTimer--;

						// ステージ3ボスの登場演出（上空から魔導降下→着地衝撃）
						if (currentStage == 2) {
							float targetBossY = groundY - boss.h;
							float bcx = boss.x + boss.w * 0.5f;
							float bcy = boss.y + boss.h * 0.5f;

							if (introTimer >= 70) {
								float dropT = 1.0f - ((introTimer - 70) / 80.0f);
								if (dropT < 0.0f) dropT = 0.0f;
								if (dropT > 1.0f) dropT = 1.0f;
								float easeDrop = dropT * dropT * dropT;
								boss.y = -140.0f + (targetBossY - (-140.0f)) * easeDrop;

								if (introTimer % 4 == 0) {
									for (int i = 0; i < kMaxIntroParticles; i++) {
										if (introParticles[i].timer <= 0) {
											introParticles[i].x = bcx + static_cast<float>((rand() % 41) - 20);
											introParticles[i].y = boss.y + static_cast<float>(rand() % 30);
											introParticles[i].vx = static_cast<float>((rand() % 31) - 15) * 0.1f;
											introParticles[i].vy = -1.5f - static_cast<float>(rand() % 20) * 0.1f;
											introParticles[i].size = static_cast<float>(3 + rand() % 4);
											introParticles[i].maxTimer = 22 + rand() % 12;
											introParticles[i].timer = introParticles[i].maxTimer;
											introParticles[i].color = (i % 2 == 0) ? 0xCC66FF00 : 0x55EEFF00;
											break;
										}
									}
								}

								if (introTimer == 70) {
									boss.y = targetBossY;
									boss.flash = 14;
									introRingTimer = 30;
									shake = 18;
									jesseBreakHandle = Novice::PlayAudio(jesseBreakSound, false, 0.8f);

									for (int i = 0; i < kMaxIntroParticles; i++) {
										float ang = (2.0f * kPi / kMaxIntroParticles) * i + static_cast<float>(rand() % 10) * 0.04f;
										float spd = 3.0f + static_cast<float>(rand() % 50) * 0.1f;
										introParticles[i].x = bcx;
										introParticles[i].y = groundY - 12.0f;
										introParticles[i].vx = cosf(ang) * spd;
										introParticles[i].vy = sinf(ang) * spd - 2.0f;
										introParticles[i].size = static_cast<float>(4 + rand() % 5);
										introParticles[i].maxTimer = 35 + rand() % 20;
										introParticles[i].timer = introParticles[i].maxTimer;
										int colPick = rand() % 3;
										if (colPick == 0) introParticles[i].color = 0xCC55FF00;
										else if (colPick == 1) introParticles[i].color = 0x44EEFF00;
										else introParticles[i].color = 0xFFFFFF00;
									}
								}
							}
							else {
								boss.y = targetBossY + sinf(introTimer * 0.22f) * 4.0f;
								if (introTimer == 0) {
									boss.y = targetBossY;
								}
							}
							(void)bcy;
						}

						// 登場モーションにパーティクル発生
						if (currentStage == 0 && introTimer == 75) {
							float bcx = boss.x + boss.w * 0.5f;
							float bcy = boss.y + boss.h * 0.5f;
							introRingTimer = 25;
							shake = 8;

							for (int i = 0; i < kMaxIntroParticles; i++) {
								float ang = (2.0f * kPi / kMaxIntroParticles) * i + static_cast<float>(rand() % 10) * 0.05f;
								float spd = 2.5f + static_cast<float>(rand() % 45) * 0.1f;
								introParticles[i].x = bcx + cosf(ang) * 10.0f;
								introParticles[i].y = bcy + sinf(ang) * 15.0f;
								introParticles[i].vx = cosf(ang) * spd;
								introParticles[i].vy = sinf(ang) * spd - 1.2f;
								introParticles[i].size = static_cast<float>(4 + rand() % 5);
								introParticles[i].maxTimer = 35 + rand() % 20;
								introParticles[i].timer = introParticles[i].maxTimer;
								// 紫・真紅・白の魔力カラーをランダム
								int colPick = rand() % 3;
								if (colPick == 0) introParticles[i].color = 0xBB66FF00;
								else if (colPick == 1) introParticles[i].color = 0xFF336600;
								else introParticles[i].color = 0xFFFFFF00;
							}
						}

						if (currentStage == 0 && introTimer < 120)
						{
							bool anyBatActive = false;
							for (int i = 0; i < kMaxIntroBats; i++)
							{
								if (!introBats[i].active) continue;
								anyBatActive = true;
								introBats[i].x += introBats[i].vx;
								introBats[i].y += introBats[i].vy;
								if (introBats[i].x < -64.0f || introBats[i].x > kScreenW + 64.0f ||
									introBats[i].y < -64.0f || introBats[i].y > kScreenH + 64.0f)
								{
									introBats[i].active = false;
								}
							}
							if (anyBatActive) {
								if (!Novice::IsPlayingAudio(batHandle)) {
									batHandle = Novice::PlayAudio(batSound, true, 2.0f);
								}
							}
							else {
								if (Novice::IsPlayingAudio(batHandle)) {
									Novice::StopAudio(batHandle);
								}
							}
						}

						// 登場演出が終わった瞬間にBGM再生開始
						if (currentStage == 0 && introTimer == 0) {
							if (!Novice::IsPlayingAudio(jesseBgmHandle)) {
								jesseBgmHandle = Novice::PlayAudio(jesseBgmSound, true, 0.5f);
							}
						}
						if (currentStage == 1 && introTimer == 0) {
							if (!Novice::IsPlayingAudio(stage2BgmHandle)) {
								stage2BgmHandle = Novice::PlayAudio(stage2BgmSound, true, 0.5f);
							}
						}
						if (currentStage == 2 && introTimer == 0) {
							if (!Novice::IsPlayingAudio(stage3BgmHandle)) {
								stage3BgmHandle = Novice::PlayAudio(stage3BgmSound, true, 0.5f);
							}
						}
					}
					else
					{
						float bcx = boss.x + boss.w * 0.5f;
						float bcy = boss.y + boss.h * 0.5f;
						float pcx = player.x + player.w * 0.5f;
						float pcy = player.y + player.h * 0.5f;
						float aim = atan2f(pcy - bcy, pcx - bcx);

						if (boss.isDying) {
							if (Novice::IsPlayingAudio(jesseBgmHandle)) Novice::StopAudio(jesseBgmHandle);
							if (Novice::IsPlayingAudio(stage2BgmHandle)) Novice::StopAudio(stage2BgmHandle);
							if (Novice::IsPlayingAudio(stage3BgmHandle)) Novice::StopAudio(stage3BgmHandle);
							boss.dieTimer++;
							if (boss.dieTimer == 1)
							{
								jesseDownHandle = Novice::PlayAudio(jesseDownSound, false, 1.0f);
							}
							if (boss.type == 2) {
								// ステージ3ボスは浮遊しながら魔導の光へ収束して消滅
								boss.y -= 0.7f;
								if (boss.y < 140.0f) boss.y = 140.0f;
								if (boss.dieTimer % 6 == 0 && boss.dieTimer < 110) {
									for (int i = 0; i < kMaxIntroParticles; i++) {
										if (introParticles[i].timer <= 0) {
											float ang = static_cast<float>(rand() % 360) * (kPi / 180.0f);
											float spd = 2.0f + static_cast<float>(rand() % 40) * 0.1f;
											introParticles[i].x = bcx;
											introParticles[i].y = bcy;
											introParticles[i].vx = cosf(ang) * spd;
											introParticles[i].vy = sinf(ang) * spd;
											introParticles[i].size = static_cast<float>(4 + rand() % 5);
											introParticles[i].maxTimer = 28 + rand() % 14;
											introParticles[i].timer = introParticles[i].maxTimer;
											introParticles[i].color = (i % 2 == 0) ? 0xCC55FF00 : 0x55EEFF00;
											break;
										}
									}
								}
								if (boss.dieTimer >= 110) {
									boss.hidden = true;
								}
							}
							else if (boss.y + boss.h < groundY) {
								boss.vy += kGravity;
								boss.y += boss.vy;
								if (boss.y + boss.h >= groundY) {
									boss.y = groundY - boss.h;
									boss.vy = 0.0f;
								}
							}

							if (boss.dieTimer >= 150 && !isVictoryTransition)
							{
								if (bestFrames[currentStage] == 0 || playFrames < bestFrames[currentStage]) {
									bestFrames[currentStage] = playFrames;
								}
								isVictoryTransition = true;
							}
						}
						else if (clearBannerTimer > 0)
						{
							// クリア演出中はボス停止
						}
						else if (boss.isBroken) {
							boss.breakTimer--;
							boss.hidden = false;
							boss.timeStopTimer = 0;
							boss.timeStopPrepTimer = 0;
							if (boss.y + boss.h < groundY) {
								boss.vy += kGravity;
								boss.y += boss.vy;
								if (boss.y + boss.h >= groundY) {
									boss.y = groundY - boss.h;
									boss.vy = 0.0f;
								}
							}
							if (boss.breakTimer <= 0) {
								boss.isBroken = false;
								boss.breakGauge = boss.maxBreakGauge;
								boss.state = 0;
								boss.timer = (boss.type == 2) ? 120 : 60;
							}
						}
						else {
							if (boss.type == 0) {
								if (boss.muzzleFlashTimer > 0) boss.muzzleFlashTimer--;
								switch (boss.state) {
								case 0:
									boss.dir = (pcx > bcx) ? 1 : -1;
									boss.x += boss.dir * 1.5f;
									boss.timer--;
									if (boss.timer <= 0) {
										int pick = rand() % 3;
										if (pick == 0) {
											boss.state = 1;
											boss.timer = 70;
											boss.aimAngle = aim;
											jesseToTakeastnceHandle = Novice::PlayAudio(jesseToTakeastnceSound, false, 0.8f);
										}
										else if (pick == 1) {
											boss.state = 2;
											boss.timer = 70;
											boss.aimAngle = aim;
											jesseToTakeastnceHandle = Novice::PlayAudio(jesseToTakeastnceSound, false, 0.8f);
										}
										else {
											boss.state = 3;
											boss.timer = 100;
											boss.isRareMeteor = (rand() % 7 == 0);
											jesseChargeHandle = Novice::PlayAudio(jesseChargeSound, false, 0.7f);
										}
									}
									break;
								case 1:
									boss.dir = (pcx > bcx) ? 1 : -1;
									if (boss.timer > 45) {
										boss.aimAngle = aim;
									}
									else if (boss.timer > 0 && boss.timer % 15 == 0) {
										boss.aimAngle = aim;
										FireAngle(ebullets, bcx, bcy - 20.0f, boss.aimAngle, 9.0f, 8.0f);
										jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
										boss.x -= boss.dir * 8.0f;
										boss.muzzleFlashTimer = 6;
									}
									boss.timer--;
									if (boss.timer <= 0) { boss.state = 0; boss.timer = 70; }
									break;
								case 2:
									boss.dir = (pcx > bcx) ? 1 : -1;
									if (boss.timer > 35) {
										boss.aimAngle = aim;
									}
									else if (boss.timer == 35)
									{
										jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
										for (int i = -1; i <= 1; i++) {
											FireAngle(ebullets, bcx, bcy - 10.0f, boss.aimAngle + i * 0.2f, 7.0f, 10.0f);
										}
										boss.x -= boss.dir * 14.0f;
										boss.muzzleFlashTimer = 8;
									}
									boss.timer--;
									if (boss.timer <= 0) { boss.state = 0; boss.timer = 90; }
									break;
								case 3:
									boss.dir = (pcx > bcx) ? 1 : -1;
									if (boss.timer == 40)
									{
										if (Novice::IsPlayingAudio(jesseChargeHandle))
										{
											Novice::StopAudio(jesseChargeHandle);
										}
										jesseMeteorHandle = Novice::PlayAudio(jesseMeteorSound, false, 1.5f);
									}
									if (boss.timer <= 40) {
										boss.x += boss.dir * 1.5f;
									}
									boss.timer--;
									if (boss.timer <= 40 && boss.timer > 0 && boss.timer % 3 == 0) {
										float startX = static_cast<float>(rand() % kScreenW);
										float targetX = static_cast<float>(rand() % kScreenW);
										float meteorVx = (targetX - startX) / 55.0f;
										FireEBullet(ebullets, startX, -40.0f, meteorVx, 10.0f, 15.0f, false, true, false, false, false, boss.isRareMeteor);
									}
									if (boss.timer <= 0) { boss.state = 0; boss.timer = 70; }
									break;
								case 4:
									boss.timer--;
									if (boss.timer <= 0) { boss.state = 0; boss.timer = 60; }
									break;
								}
							}
							else if (boss.type == 1) {
								switch (boss.state) {
									
								case 0:
									if (boss.timer <= 0) {
										int pick = rand() % 4;
										if (pick == 0) {
											boss.state = 2;
											boss.timer = 25;
										}
										else if (pick == 1 || pick == 2) {
											boss.state = 3;
											boss.timer = 25;
										}
										else {
											boss.state = 6;
											boss.timer = 60;
										}
										break;
									}
								case 1:
									boss.dir = (pcx > bcx) ? 1 : -1;
									boss.x += boss.dir * 2.5f;
									boss.timer--;
									if (boss.timer <= 0) {
										boss.state = rand() % 4 + 2;
										if (boss.state == 1) { boss.timer = 30; boss.dir = (pcx > bcx) ? 1 : -1; }
										else { boss.timer = 25; }
									}
									break;
								case 2:
									boss.x += boss.dir * 16.0f;
									boss.timer--;
									if (boss.x <= 0.0f || boss.x + boss.w >= kScreenW || boss.timer <= 0) {
										shake = 12; boss.state = 0; boss.timer = 80;
									}
									break;
								case 3:
									boss.timer--;
									if (boss.timer <= 0) {
										boss.vy = -22.0f;
										boss.vx = Clamp((pcx - bcx) / 30.0f, -8.0f, 8.0f);
										boss.state = 4;
									}
									break;
								case 4:
									boss.vy += kGravity;
									boss.x += boss.vx;
									boss.y += boss.vy;
									boss.x = Clamp(boss.x, 0.0f, kScreenW - boss.w);
									if (boss.y + boss.h >= groundY) {
										boss.y = groundY - boss.h;
										boss.vy = 0.0f;
										shake = 18;

										// 従来の左右衝撃波（パリィで消去）
										FireEBullet(ebullets, boss.x, groundY - 14.0f, -8.0f, 0.0f, 16.0f, true);
										FireEBullet(ebullets, boss.x + boss.w, groundY - 14.0f, 8.0f, 0.0f, 16.0f, true);

										// 追加：パリィで反射できる弾（ブレイクゲージを削る用）
										float hitCx = boss.x + boss.w * 0.5f;
										float hitCy = boss.y + boss.h * 0.5f;
										float toPlayer = atan2f((player.y + player.h * 0.5f) - hitCy, (player.x + player.w * 0.5f) - hitCx);
										FireAngle(ebullets, hitCx, hitCy, toPlayer, 7.5f, 11.0f, false);

										jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
										boss.state = 0;
										boss.timer = 90;
									}


									break;
								case 5:
									/*boss.timer--;
									if (boss.timer <= 0) { boss.state = 0; boss.timer = 60; }
									break;*/
									boss.timer--;

									if (boss.timer <= 0) {
										boss.state = 6;
										boss.timer = 60; // 反転攻撃の時間に合わせて調整
									}
									break;


								case 6:
									PrintfCenter(640, 200, "REVERSE ATTACK!!");
									if (!isReverseAttackUsed) {
										isScreenReversex = !isScreenReversex;
										isScreenReversey = !isScreenReversey;
										isReverseAttackUsed = true;
									}
									boss.timer--;
									if (boss.timer <= 0) {
										boss.state = 0;
										boss.timer = 90;
										isReverseAttackUsed = false;
									}
									break;
								}
							}
							else {
								if (boss.phase == 1 && boss.hp < static_cast<int>(boss.maxHp * 0.6f)) {
									boss.phase = 2;
									stage3Phase2BgTintTimer = kStage3Phase2BgTintDuration;
									boss.hidden = false;
									boss.vx = 0.0f;
									boss.vy = 0.0f;
									boss.y = groundY - boss.h;
									boss.state = 0;
									boss.timer = 90;
									boss.currentPattern = -1;
									boss.timeStopTimer = 0;
									boss.timeStopPrepTimer = 0;
									boss.flash = 20;
									shake = 18;
									for (int i = 0; i < kMaxLasers; i++) lasers[i].active = false;
									RefillStage3Patterns(boss);
								}

								// ダウン中でない間は、横のダッシュ中を除き常にプレイヤーのいる方向を向く
								bool isHorizontalDash = (boss.state == 1 && boss.currentPattern == 0 && boss.subState == 2);
								if (!boss.isBroken && !isHorizontalDash) {
									boss.dir = (pcx >= bcx) ? 1 : -1;
								}

								// ステージ3ボスの浮遊ループアニメ更新（1〜4コマ目 = index 0〜3）
								if (!isTimeStopped && !boss.isBroken && !boss.hidden) {
									boss3FloatAnimTimer++;
									if (boss3FloatAnimTimer >= kBoss3FloatAnimSpeed) {
										boss3FloatAnimTimer = 0;
										boss3FloatAnimFrame = (boss3FloatAnimFrame + 1) % kBoss3FloatFrameCount;
									}
								}

								if (boss.state == 0) {
									boss.hidden = false;
									boss.vx = 0.0f;
									boss.vy = 0.0f;
									boss.y = groundY - boss.h;
									boss.timer--;
									if (boss.timer <= 0) {
										boss.currentPattern = PopStage3Pattern(boss);
										boss.state = 1;
										boss.subState = 0;
										boss.subTimer = 0;
										boss.repeatCount = 0;
										boss.timeStopPrepTimer = 0;
										if (boss.currentPattern >= 7 && boss.currentPattern <= 10) {
											Novice::PlayAudio(clock1Sound, false, 0.8f);
										}
									}
								}
								else if (boss.state == 1) {
									if (boss.currentPattern >= 7 && boss.currentPattern <= 10 && boss.timeStopPrepTimer < 60) {
										boss.timeStopPrepTimer++;
										if (boss.timeStopPrepTimer == 60) {
											boss.subTimer = 0;
										}
									}
									else {
										switch (boss.currentPattern) {
										case 0:
											if (boss.subState == 0) {
												boss.hidden = true;
												boss.subTimer++;
												if (boss.subTimer >= 35) {
													float behindOffset = 150.0f;
													float spawnCx = pcx - player.dir * behindOffset;
													if (spawnCx < 40.0f || spawnCx > kScreenW - 40.0f) {
														spawnCx = pcx + player.dir * behindOffset;
													}
													boss.x = Clamp(spawnCx - boss.w * 0.5f, 0.0f, kScreenW - boss.w);
													boss.y = groundY - boss.h;
													boss.dir = (pcx >= boss.x + boss.w * 0.5f) ? 1 : -1;
													boss.hidden = false;
													boss.flash = 8;
													boss.subState = 1;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 1) {
												boss.subTimer++;
												if (boss.subTimer >= 12) {
													boss.subState = 2;
													boss.subTimer = 0;
													Novice::PlayAudio(freeze08Sound, false, 0.8f);
												}
											}
											else if (boss.subState == 2) {
												boss.x += boss.dir * 22.0f;
												boss.subTimer++;
												if (boss.x <= 0.0f || boss.x + boss.w >= kScreenW || boss.subTimer >= 35) {
													shake = 10;
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 1:
											if (boss.subState == 0) {
												boss.hidden = true;
												boss.subTimer++;
												if (boss.subTimer >= 35) {
													boss.x = Clamp(pcx - boss.w * 0.5f, 0.0f, kScreenW - boss.w);
													boss.y = 70.0f;
													boss.hidden = false;
													boss.flash = 8;
													boss.subState = 1;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 1) {
												boss.subTimer++;
												if (boss.subTimer >= 12) {
													boss.subState = 2;
													boss.vy = 26.0f;
													Novice::PlayAudio(freeze08Sound, false, 0.8f);
												}
											}
											else if (boss.subState == 2) {
												boss.y += boss.vy;
												if (boss.y + boss.h >= groundY) {
													boss.y = groundY - boss.h;
													boss.vy = 0.0f;
													shake = 14;
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 2:
											boss.subTimer++;
											if (boss.subTimer % 45 == 1) {
												FireEBullet(ebullets, 10.0f, groundY - 14.0f, 7.0f, 0.0f, 12.0f, false, false, true);
												FireEBullet(ebullets, kScreenW - 10.0f, groundY - 14.0f, -7.0f, 0.0f, 12.0f, false, false, true);
												jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
											}
											if (boss.subTimer % 36 == 18) {
												FireAngle(ebullets, bcx, bcy, aim, 8.0f, 10.0f, false);
												jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
											}
											if (boss.subTimer >= 210) {
												boss.state = 0;
												boss.timer = 120;
											}
											break;

										case 3:
											if (boss.subState == 0) {
												boss.startX = boss.x;
												boss.startY = boss.y;
												boss.targetX = static_cast<float>(100 + rand() % (kScreenW - 200));
												boss.targetY = static_cast<float>(90 + rand() % 220);
												boss.subState = 1;
												boss.subTimer = 0;
											}
											else if (boss.subState == 1) {
												boss.subTimer++;
												float t = boss.subTimer / 20.0f;
												boss.x = boss.startX + (boss.targetX - boss.startX) * t;
												boss.y = boss.startY + (boss.targetY - boss.startY) * t;
												if (boss.subTimer >= 20) {
													float curCx = boss.x + boss.w * 0.5f;
													float curCy = boss.y + boss.h * 0.5f;
													float ang = atan2f(pcy - curCy, pcx - curCx);
													float endX, endY;
													CalcRayEnd(curCx, curCy, ang, groundY, &endX, &endY);
													SpawnLaser(lasers, curCx, curCy, endX, endY, 22.0f, 35, 16, true);
													boss.subState = 2;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 2) {
												boss.subTimer++;
												if (boss.subTimer >= 52) {
													boss.y = groundY - boss.h;
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 4:
											if (boss.subState == 0) {
												boss.startX = boss.x;
												boss.startY = boss.y;
												boss.targetX = kScreenW * 0.5f - boss.w * 0.5f;
												boss.targetY = 180.0f;
												boss.subState = 1;
												boss.subTimer = 0;
											}
											else if (boss.subState == 1) {
												boss.subTimer++;
												float t = boss.subTimer / 25.0f;
												boss.x = boss.startX + (boss.targetX - boss.startX) * t;
												boss.y = boss.startY + (boss.targetY - boss.startY) * t;
												if (boss.subTimer >= 25) {
													boss.subState = 2;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 2) {
												boss.subTimer++;
												if (boss.subTimer % 18 == 1 && boss.subTimer <= 220) {
													float curCx = boss.x + boss.w * 0.5f;
													float curCy = boss.y + boss.h * 0.5f;
													float degOffset = static_cast<float>((rand() % 121) - 60);
													float ang = -kPi * 0.5f + degOffset * (kPi / 180.0f);
													float endX, endY;
													CalcRayEnd(curCx, curCy, ang, groundY, &endX, &endY);
													SpawnLaser(lasers, curCx, curCy, endX, endY, 22.0f, 25, 14, true);
												}
												if (boss.subTimer >= 260) {
													boss.y = groundY - boss.h;
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 5:
											if (boss.subState == 0) {
												boss.startX = boss.x;
												boss.startY = boss.y;
												boss.targetX = kScreenW - boss.w - 40.0f;
												boss.targetY = 120.0f;
												boss.subState = 1;
												boss.subTimer = 0;
											}
											else if (boss.subState == 1) {
												boss.subTimer++;
												float t = boss.subTimer / 25.0f;
												boss.x = boss.startX + (boss.targetX - boss.startX) * t;
												boss.y = boss.startY + (boss.targetY - boss.startY) * t;
												if (boss.subTimer >= 25) {
													boss.subState = 2;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 2) {
												boss.x -= 11.0f;
												boss.subTimer++;
												if (boss.subTimer % 8 == 0) {
													bool isBullet2 = ((boss.subTimer / 8) % 2 == 0);
													float bvx = static_cast<float>((rand() % 5) - 2);
													FireEBullet(ebullets, bcx, bcy, bvx, -2.0f, 10.0f, false, false, isBullet2, true, isBullet2);
													jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
												}
												if (boss.x <= 40.0f) {
													boss.x = 40.0f;
													boss.subState = 3;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 3) {
												boss.x += 11.0f;
												boss.subTimer++;
												if (boss.subTimer % 8 == 0) {
													bool isBullet2 = ((boss.subTimer / 8) % 2 == 0);
													float bvx = static_cast<float>((rand() % 5) - 2);
													FireEBullet(ebullets, bcx, bcy, bvx, -2.0f, 10.0f, false, false, isBullet2, true, isBullet2);
													jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
												}
												if (boss.x >= kScreenW - boss.w - 40.0f) {
													boss.y = groundY - boss.h;
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 6:
											if (boss.subState == 0) {
												boss.startX = boss.x;
												boss.startY = boss.y;
												boss.targetX = 980.0f;
												boss.targetY = 200.0f;
												boss.subState = 1;
												boss.subTimer = 0;
											}
											else if (boss.subState == 1) {
												boss.subTimer++;
												float t = boss.subTimer / 25.0f;
												boss.x = boss.startX + (boss.targetX - boss.startX) * t;
												boss.y = boss.startY + (boss.targetY - boss.startY) * t;
												if (boss.subTimer >= 25) {
													boss.subState = 2;
													boss.subTimer = 0;
													boss.angleOffset = 0.0f;
													SpawnLaser(lasers, kScreenW - 20.0f, 0.0f, kScreenW - 20.0f, groundY, 36.0f, 25, 260, false, true, -kScreenW / 260.0f, true);
												}
											}
											else if (boss.subState == 2) {
												boss.subTimer++;
												if (boss.subTimer % 28 == 1 && boss.subTimer <= 220) {
													float curCx = boss.x + boss.w * 0.5f;
													float curCy = boss.y + boss.h * 0.5f;
													for (int i = 0; i < 16; i++) {
														float ang = boss.angleOffset + i * (2.0f * kPi / 16.0f);
														bool isBullet2 = (i % 2 == 1);
														FireAngle(ebullets, curCx, curCy, ang, 5.2f, 8.0f, isBullet2);
													}
													jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
													boss.angleOffset += 5.0f * (kPi / 180.0f);
												}
												if (boss.subTimer == 130) {
													SpawnLaser(lasers, kScreenW - 20.0f, 0.0f, kScreenW - 20.0f, groundY, 36.0f, 25, 130, false, true, -kScreenW / 130.0f, true);
												}
												if (boss.subTimer >= 260) {
													boss.y = groundY - boss.h;
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 7:
											if (boss.subState == 0) {
												boss.timeStopTimer = 90;
												boss.subState = 1;
												boss.subTimer = 0;
												shake = 12;
												Novice::PlayAudio(clock2Sound, false, 0.9f);

												const float dist = 160.0f;
												for (int k = 0; k < 4; k++) {
													float ang = k * (kPi * 0.5f);
													float bx = pcx + cosf(ang) * dist;
													float by = pcy + sinf(ang) * dist;

													for (int i = 0; i < kMaxEBullets; i++) {
														if (!ebullets[i].active) {
															ebullets[i].active = true;
															ebullets[i].x = bx;
															ebullets[i].y = by;
															ebullets[i].vx = 0.0f;
															ebullets[i].vy = 0.0f;
															ebullets[i].r = 11.0f;
															ebullets[i].wave = false;
															ebullets[i].reflected = false;
															ebullets[i].meteor = false;
															ebullets[i].unparryable = true;
															ebullets[i].useGravity = false;
															ebullets[i].spawnLaserOnLand = false;
															ebullets[i].waitTimeStop = true;
															ebullets[i].aimX = pcx;
															ebullets[i].aimY = pcy;
															ebullets[i].launchSpeed = 11.5f;
															break;
														}
													}
												}
											}
											else if (boss.subState == 1) {
												boss.timeStopTimer--;
												for (int i = 0; i < kMaxEBullets; i++) {
													if (ebullets[i].active && ebullets[i].waitTimeStop) {
														ebullets[i].aimX = pcx;
														ebullets[i].aimY = pcy;
													}
												}
												if (boss.timeStopTimer <= 0) {
													boss.timeStopTimer = 0;
													for (int i = 0; i < kMaxEBullets; i++) {
														if (ebullets[i].active && ebullets[i].waitTimeStop) {
															ebullets[i].waitTimeStop = false;
															float ang = atan2f(ebullets[i].aimY - ebullets[i].y, ebullets[i].aimX - ebullets[i].x);
															ebullets[i].vx = cosf(ang) * ebullets[i].launchSpeed;
															ebullets[i].vy = sinf(ang) * ebullets[i].launchSpeed;
														}
													}
													jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
													boss.subState = 2;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 2) {
												boss.subTimer++;
												if (boss.subTimer >= 40) {
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 8:
											if (boss.subState == 0) {
												boss.timeStopTimer = 90;
												boss.subState = 1;
												boss.subTimer = 0;
												shake = 12;
												Novice::PlayAudio(clock2Sound, false, 0.9f);

												const float dist = 160.0f;
												for (int k = 0; k < 4; k++) {
													float ang = (45.0f * (kPi / 180.0f)) + k * (kPi * 0.5f);
													float bx = pcx + cosf(ang) * dist;
													float by = pcy + sinf(ang) * dist;

													for (int i = 0; i < kMaxEBullets; i++) {
														if (!ebullets[i].active) {
															ebullets[i].active = true;
															ebullets[i].x = bx;
															ebullets[i].y = by;
															ebullets[i].vx = 0.0f;
															ebullets[i].vy = 0.0f;
															ebullets[i].r = 11.0f;
															ebullets[i].wave = false;
															ebullets[i].reflected = false;
															ebullets[i].meteor = false;
															ebullets[i].unparryable = true;
															ebullets[i].useGravity = false;
															ebullets[i].spawnLaserOnLand = false;
															ebullets[i].waitTimeStop = true;
															ebullets[i].aimX = pcx;
															ebullets[i].aimY = pcy;
															ebullets[i].launchSpeed = 11.5f;
															break;
														}
													}
												}
											}
											else if (boss.subState == 1) {
												boss.timeStopTimer--;
												for (int i = 0; i < kMaxEBullets; i++) {
													if (ebullets[i].active && ebullets[i].waitTimeStop) {
														ebullets[i].aimX = pcx;
														ebullets[i].aimY = pcy;
													}
												}
												if (boss.timeStopTimer <= 0) {
													boss.timeStopTimer = 0;
													for (int i = 0; i < kMaxEBullets; i++) {
														if (ebullets[i].active && ebullets[i].waitTimeStop) {
															ebullets[i].waitTimeStop = false;
															float ang = atan2f(ebullets[i].aimY - ebullets[i].y, ebullets[i].aimX - ebullets[i].x);
															ebullets[i].vx = cosf(ang) * ebullets[i].launchSpeed;
															ebullets[i].vy = sinf(ang) * ebullets[i].launchSpeed;
														}
													}
													jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
													boss.subState = 2;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 2) {
												boss.subTimer++;
												if (boss.subTimer >= 40) {
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 9:
											if (boss.subState == 0) {
												boss.timeStopTimer = 90;
												boss.subState = 1;
												boss.subTimer = 0;
												shake = 12;
												Novice::PlayAudio(clock2Sound, false, 0.9f);

												const float dist = 170.0f;
												for (int k = 0; k < 8; k++) {
													float ang = k * (2.0f * kPi / 8.0f);
													float bx = pcx + cosf(ang) * dist;
													float by = pcy + sinf(ang) * dist;

													for (int i = 0; i < kMaxEBullets; i++) {
														if (!ebullets[i].active) {
															ebullets[i].active = true;
															ebullets[i].x = bx;
															ebullets[i].y = by;
															ebullets[i].vx = 0.0f;
															ebullets[i].vy = 0.0f;
															ebullets[i].r = 10.0f;
															ebullets[i].wave = false;
															ebullets[i].reflected = false;
															ebullets[i].meteor = false;
															ebullets[i].unparryable = false;
															ebullets[i].useGravity = false;
															ebullets[i].spawnLaserOnLand = false;
															ebullets[i].waitTimeStop = true;
															ebullets[i].aimX = pcx;
															ebullets[i].aimY = pcy;
															ebullets[i].launchSpeed = 10.0f;
															break;
														}
													}
												}
											}
											else if (boss.subState == 1) {
												boss.timeStopTimer--;
												for (int i = 0; i < kMaxEBullets; i++) {
													if (ebullets[i].active && ebullets[i].waitTimeStop) {
														ebullets[i].aimX = pcx;
														ebullets[i].aimY = pcy;
													}
												}
												if (boss.timeStopTimer <= 0) {
													boss.timeStopTimer = 0;
													for (int i = 0; i < kMaxEBullets; i++) {
														if (ebullets[i].active && ebullets[i].waitTimeStop) {
															ebullets[i].waitTimeStop = false;
															float ang = atan2f(ebullets[i].aimY - ebullets[i].y, ebullets[i].aimX - ebullets[i].x);
															ebullets[i].vx = cosf(ang) * ebullets[i].launchSpeed;
															ebullets[i].vy = sinf(ang) * ebullets[i].launchSpeed;
														}
													}
													jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
													boss.subState = 2;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 2) {
												boss.subTimer++;
												if (boss.subTimer >= 40) {
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;

										case 10:
											if (boss.subState == 0) {
												boss.timeStopTimer = 90;
												boss.subState = 1;
												boss.subTimer = 0;
												shake = 14;
												Novice::PlayAudio(clock2Sound, false, 0.9f);

												for (int k = 0; k < 10; k++) {
													float bx = static_cast<float>(50 + rand() % (kScreenW - 100));
													float by = static_cast<float>(50 + rand() % 150);
													for (int i = 0; i < kMaxEBullets; i++) {
														if (!ebullets[i].active) {
															ebullets[i].active = true;
															ebullets[i].x = bx;
															ebullets[i].y = by;
															ebullets[i].vx = 0.0f;
															ebullets[i].vy = 0.0f;
															ebullets[i].r = 9.0f;
															ebullets[i].wave = false;
															ebullets[i].reflected = false;
															ebullets[i].meteor = false;
															ebullets[i].unparryable = false;
															ebullets[i].useGravity = false;
															ebullets[i].spawnLaserOnLand = false;
															ebullets[i].waitTimeStop = true;
															break;
														}
													}
												}
												for (int k = 0; k < 20; k++) {
													float bx = static_cast<float>(30 + rand() % (kScreenW - 60));
													float by = static_cast<float>(30 + rand() % 200);
													for (int i = 0; i < kMaxEBullets; i++) {
														if (!ebullets[i].active) {
															ebullets[i].active = true;
															ebullets[i].x = bx;
															ebullets[i].y = by;
															ebullets[i].vx = 0.0f;
															ebullets[i].vy = 0.0f;
															ebullets[i].r = 9.0f;
															ebullets[i].wave = false;
															ebullets[i].reflected = false;
															ebullets[i].meteor = false;
															ebullets[i].unparryable = true;
															ebullets[i].useGravity = false;
															ebullets[i].spawnLaserOnLand = true;
															ebullets[i].waitTimeStop = true;
															break;
														}
													}
												}
											}
											else if (boss.subState == 1) {
												boss.timeStopTimer--;
												if (boss.timeStopTimer <= 0) {
													boss.timeStopTimer = 0;
													for (int i = 0; i < kMaxEBullets; i++) {
														if (ebullets[i].active && ebullets[i].waitTimeStop) {
															ebullets[i].waitTimeStop = false;
															ebullets[i].vx = 0.0f;
															ebullets[i].vy = 8.0f;
														}
													}
													jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
													boss.subState = 2;
													boss.subTimer = 0;
												}
											}
											else if (boss.subState == 2) {
												boss.subTimer++;
												if (boss.subTimer >= 60) {
													boss.state = 0;
													boss.timer = 120;
												}
											}
											break;
										}
									}
								}
							}
						}
						if (currentStage == 0 && introTimer < 120)
						{
							bool anyBatActive = false;
							for (int i = 0; i < kMaxIntroBats; i++)
							{
								if (!introBats[i].active) continue;
								anyBatActive = true;
								introBats[i].x += introBats[i].vx;
								introBats[i].y += introBats[i].vy;
								if (introBats[i].x < -64.0f || introBats[i].x > kScreenW + 64.0f ||
									introBats[i].y < -64.0f || introBats[i].y > kScreenH + 64.0f)
								{
									introBats[i].active = false;
								}
							}
							if (anyBatActive) {
								if (!Novice::IsPlayingAudio(batHandle)) {
									batHandle = Novice::PlayAudio(batSound, true, 2.0f);
								}
							}
							else {
								if (Novice::IsPlayingAudio(batHandle)) {
									Novice::StopAudio(batHandle);
								}
							}
							if (boss.repelEffectTimer > 0)
							{
								boss.repelEffectTimer--;
							}
						}
						boss.x = Clamp(boss.x, 0.0f, kScreenW - boss.w);

						if (!isTimeStopped) {
							for (int i = 0; i < kMaxLasers; i++) {
								Laser& lz = lasers[i];
								if (!lz.active) continue;

								if (lz.warnTimer > 0) {
									lz.warnTimer--;
									if (lz.warnTimer == 0) {
										if (boss.type == 2) {
											Novice::PlayAudio(beamSound, false, 0.8f);
										}
										if (lz.spawnSpread && !lz.spawnedSpread) {
											lz.spawnedSpread = true;
											for (int k = 0; k < 16; k++) {
												float ang = k * (2.0f * kPi / 16.0f);
												bool isBullet2 = (k % 2 == 1);
												FireAngle(ebullets, lz.x2, lz.y2, ang, 5.5f, 8.5f, isBullet2);
											}
										}
									}
								}
								else {
									if (lz.movingVertical) {
										lz.x1 += lz.vx;
										lz.x2 += lz.vx;
										if (lz.x1 < -50.0f || lz.x1 > kScreenW + 50.0f) {
											lz.active = false;
											continue;
										}
									}
									lz.activeTimer--;
									if (lz.activeTimer <= 0) {
										lz.active = false;
										continue;
									}

									bool canHit = true;
									if (lz.airPhaseThrough && !player.onGround) {
										canHit = false;
									}

									if (canHit && player.invincible == 0 && player.dashTimer == 0) {
										if (HitLineBox(lz.x1, lz.y1, lz.x2, lz.y2, lz.width * 0.5f, player.x, player.y, player.w, player.h)) {
											HurtPlayer(player, hitSound);
										}
									}
								}
							}
						}

						if (!isTimeStopped) {
							for (int i = 0; i < kMaxEBullets; i++) {
								EBullet& b = ebullets[i];
								if (!b.active) continue;

								if (b.waitTimeStop) continue;

								if (b.useGravity) {
									b.vy += kGravity * 0.45f;
								}

								b.x += b.vx;
								b.y += b.vy;

								if (b.spawnLaserOnLand && b.y >= groundY) {
									SpawnLaser(lasers, b.x, 0.0f, b.x, groundY, 26.0f, 30, 15, false);
									b.active = false;
									continue;
								}

								if (b.x < -60.0f || b.x > kScreenW + 60.0f || b.y < -120.0f || b.y > kScreenH + 60.0f) {
									b.active = false;
									continue;
								}

								if (b.reflected) {
									if (!boss.hidden && HitBox(b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f, boss.x, boss.y, boss.w, boss.h)) {
										b.active = false;
										bool wasBroken = boss.isBroken;
										DamageBossBreak(boss, 150, shake);
										if (boss.type == 0)
										{
											parryHitHandle = Novice::PlayAudio(parryHitSound, false, 1.0f);
										}
										if (!wasBroken && boss.isBroken && boss.type == 0)
										{
											jesseBreakHandle = Novice::PlayAudio(jesseBreakSound, false, 1.0f);
											if (Novice::IsPlayingAudio(jesseChargeHandle))
											{
												Novice::StopAudio(jesseChargeHandle);
											}
										}
										boss.flash = 10;
										shake = 8;
									}
									continue;
								}

								if (!b.unparryable && player.parryTimer > 0 && HitBox(player.x - 24.0f, player.y - 24.0f, player.w + 48.0f, player.h + 48.0f, b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f)) {
									if (b.wave) {
										b.active = false;
									}
									else {
										b.reflected = true;
										b.useGravity = false;
										float ang = atan2f(bcy - b.y, bcx - b.x);
										b.vx = cosf(ang) * 14.0f;
										b.vy = sinf(ang) * 14.0f;
										b.r = 14.0f;
									}

									player.parryCooldown = 0;
									player.invincible = 20;
									player.parryFlash = 10;
									parryHandle = Novice::PlayAudio(parrySound, false, 0.8f);
									shake = 6;
								}
								else if (player.invincible == 0 && player.dashTimer == 0 &&
									HitBox(player.x, player.y, player.w, player.h, b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f)) {
									HurtPlayer(player, hitSound);
									if (!b.wave) b.active = false;
								}
							}
						}

						if (boss.type == 2) {
							bool bossRushActive = (boss.state == 1 && (boss.currentPattern == 0 || boss.currentPattern == 1) && boss.subState == 2);
							if (bossRushActive && !boss.isBroken && !boss.hidden && HitBox(player.x, player.y, player.w, player.h, boss.x, boss.y, boss.w, boss.h)) {
								if (player.invincible == 0 && player.dashTimer == 0) {
									HurtPlayer(player, hitSound);
								}
							}
						}
						else if (!boss.isBroken && !boss.hidden && !boss.isDying && HitBox(player.x, player.y, player.w, player.h, boss.x, boss.y, boss.w, boss.h)) {
							if (player.parryTimer > 0) {
								boss.state = 4;
								boss.timer = 70;
								boss.flash = 8;
								player.invincible = 30;
								player.parryCooldown = 0;
								player.parryFlash = 10;
								parryHandle = Novice::PlayAudio(parrySound, false, 0.8f);
								player.vy = -9.0f;
								player.onGround = false;
								shake = 10;
							}
							else if (player.invincible == 0 && player.dashTimer == 0) {
								HurtPlayer(player, hitSound);
							}
						}
					}

					if (boss.hp <= 0) {
						boss.hp = 0;
						for (int i = 0; i < kMaxEBullets; i++) ebullets[i].active = false;
						for (int i = 0; i < kMaxLasers; i++) lasers[i].active = false;

						if (boss.type == 0 || boss.type == 2||boss.type==1) {
							if (!boss.isDying) {
								boss.isDying = true;
								boss.dieTimer = 0;
								clearBannerTimer = 150;
								boss.isBroken = false;
								boss.repelEffectTimer = 0;
								boss.timeStopTimer = 0;
								boss.timeStopPrepTimer = 0;
								boss.dir = ((player.x + player.w * 0.5f) > (boss.x + boss.w * 0.5f)) ? 1 : -1;
								CancelAttack(player);
								shake = 25;
								hitStopTimer = 15;
								jesseShootDownHandle = Novice::PlayAudio(jesseShootDownSound, false, 1.0f);
								if (Novice::IsPlayingAudio(jesseChargeHandle)) {
									Novice::StopAudio(jesseChargeHandle);
								}
								//撃破時のパーティクル発生
								float bcx = boss.x + boss.w * 0.5f;
								float bcy = boss.y + boss.h * 0.5f;
								for (int i = 0; i < 24; i++) {
									float ang = (2.0f * kPi / 24.0f) * i + static_cast<float>(rand() % 10) * 0.05f;
									float spd = 3.0f + static_cast<float>(rand() % 40) * 0.1f;
									introParticles[i].x = bcx;
									introParticles[i].y = bcy;
									introParticles[i].vx = cosf(ang) * spd;
									introParticles[i].vy = sinf(ang) * spd - 1.5f;
									introParticles[i].size = static_cast<float>(4 + rand() % 4);
									introParticles[i].maxTimer = 30 + rand() % 15;
									introParticles[i].timer = introParticles[i].maxTimer;
									// 紫・シアン・白の魔力カラー
									int colPick = rand() % 3;
									if (colPick == 0) introParticles[i].color = 0xBB66FF00;
									else if (colPick == 1) introParticles[i].color = (boss.type == 2) ? 0x44EEFF00 : 0xFF448800;
									else introParticles[i].color = 0xFFFFFF00;
								}
							}
						}
						else {
							// ステージ2も余韻を作ってから暗転
							if (clearBannerTimer == 0 && !isVictoryTransition) {
								clearBannerTimer = 150;
								shake = 20;
								hitStopTimer = 12;
							}
							else if (clearBannerTimer > 0) {
								clearBannerTimer--;
								if (clearBannerTimer <= 0) {
									if (bestFrames[currentStage] == 0 || playFrames < bestFrames[currentStage]) {
										bestFrames[currentStage] = playFrames;
									}
									isVictoryTransition = true;
								}
							}
						}
					}
					else if (player.hp <= 0)
					{
						player.hp = 0;
						if (!isGameOverTransition) {
							isGameOverTransition = true;
							gameOverTimer = 0;
							shake = 22;
							CancelAttack(player);

							//死亡SE再生
							playerDeathHandle = Novice::PlayAudio(playerDeathSound, false, 1.0f);

							// BGMやループ音を止める
							if (Novice::IsPlayingAudio(jesseBgmHandle)) Novice::StopAudio(jesseBgmHandle);
							if (Novice::IsPlayingAudio(stage2BgmHandle)) Novice::StopAudio(stage2BgmHandle);
							if (Novice::IsPlayingAudio(stage3BgmHandle)) Novice::StopAudio(stage3BgmHandle);
							if (Novice::IsPlayingAudio(jesseChargeHandle)) Novice::StopAudio(jesseChargeHandle);

							// プレイヤーの中心から四方八方に光の粒をセット
							float pcx = player.x + player.w * 0.5f;
							float pcy = player.y + player.h * 0.5f;
							for (int i = 0; i < kMaxDeathParticles; i++) {
								float ang = (2.0f * kPi / kMaxDeathParticles) * i + (i % 2) * 0.15f;
								float spd = (i % 2 == 0) ? 7.5f : 4.2f;
								deathParticles[i].x = pcx;
								deathParticles[i].y = pcy;
								deathParticles[i].vx = cosf(ang) * spd;
								deathParticles[i].vy = sinf(ang) * spd;
								deathParticles[i].size = (i % 2 == 0) ? 10.0f : 6.0f;
								deathParticles[i].color = (i % 3 == 0) ? 0xFFFFFFFF : ((i % 3 == 1) ? 0x66EEFFFF : 0xFF6688FF);
							}
						}
					}
				}
			}
		}
		// チュートリアルシーンの処理
		else if (scene == kTutorial)
		{
			if (shake > 0) shake--;
			if (boss.flash > 0) boss.flash--;
			for (int i = 0; i < kMaxDamagePopups; i++)
			{
				if (popups[i].timer > 0) popups[i].timer--;
			}

			// 終了暗転中なら画面を暗くし、真っ暗になったらステージセレクトへ
			if (isTutorialEnding) {
				fadeAlpha += kFadeSpeed;
				if (fadeAlpha >= 255) {
					fadeAlpha = 255;
					isTutorialEnding = false;
					if (Novice::IsPlayingAudio(tutorialBgmHandle))
					{
						Novice::StopAudio(tutorialBgmHandle);
					}
					for (int i = 0; i < kMaxEBullets; i++) ebullets[i].active = false;
					tut.isMsgOpen = false;
					stageSelectAnimTimer = 0;
					scene = kStageSelect;
				}
			}
			else {
				// チュートリアルBGM再生（未再生ならループ再生）
				if (!Novice::IsPlayingAudio(tutorialBgmHandle)) {
					tutorialBgmHandle = Novice::PlayAudio(tutorialBgmSound, true, 0.5f);
				}
				// 開始時のフェードイン
				if (fadeAlpha > 0) {
					fadeAlpha -= kFadeSpeed;
					if (fadeAlpha < 0) fadeAlpha = 0;
				}

				// ESC または STARTボタンでチュートリアルをスキップ
				if ((preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) || padPauseTrig)
				{
					confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
					isTutorialEnding = true;
				}
				// 説明ウィンドウ表示中はゲーム進行が止まる
				else if (tut.isMsgOpen) {
					if (pressStart) {
						confirmationHandle = Novice::PlayAudio(confirmationSound, false, 1.0f);
						if (tut.step == 5) {
							isTutorialEnding = true;
						}
						else {
							tut.isMsgOpen = false;
						}
					}
				}
				else {
					// プレイヤー移動・ジャンプ・ダッシュ・攻撃・パリィ
					player.vx = 0.0f;
					if (keys[DIK_A] || padLeftHeld) { player.vx = -kMoveSpeed; player.dir = -1; }
					if (keys[DIK_D] || padRightHeld) { player.vx = kMoveSpeed; player.dir = 1; }

					bool jumpTrigger = (preKeys[DIK_W] == 0 && keys[DIK_W] != 0) || (preKeys[DIK_SPACE] == 0 && keys[DIK_SPACE] != 0) || padJumpTrig;
					bool jumpHeld = (keys[DIK_W] != 0) || (keys[DIK_SPACE] != 0) || padJumpHeld;

					if (player.dashCooldown > 0) player.dashCooldown--;
					if (player.parryCooldown > 0) player.parryCooldown--;
					if (player.parryTimer > 0) player.parryTimer--;
					if (player.parryFlash > 0) player.parryFlash--;

					if (jumpTrigger && player.dashTimer == 0) {
						if (player.onGround) {
							CancelAttack(player);
							player.vy = kJumpPower;
							player.onGround = false;
							player.jumpCount = 1;
							jumpHandle = Novice::PlayAudio(jumpSound, false, 0.5f);
						}
						else if (player.jumpCount < 2) {
							CancelAttack(player);
							player.vy = kJumpPower * 0.9f;
							player.jumpCount = 2;
							jumpHandle = Novice::PlayAudio(jumpSound, false, 0.5f);
						}
					}
					if (!player.onGround && player.vy < 0.0f && !jumpHeld) player.vy += 1.2f;

					bool dashTrigger = (preKeys[DIK_LSHIFT] == 0 && keys[DIK_LSHIFT] != 0) || padDashTrig;
					if (dashTrigger && player.dashTimer == 0 && player.dashCooldown == 0 && player.parryTimer == 0 && (player.onGround || player.airDashLeft > 0)) {
						Novice::PlayAudio(dashSound, false, 0.8f);
						CancelAttack(player);
						player.dashTimer = 10;
						player.dashCooldown = 35;
						player.dashDir = player.dir;
						if (!player.onGround) player.airDashLeft--;
					}

					// Step3でパリィ解禁
					if (tut.step >= 3 && (Novice::IsTriggerMouse(1) || padParryTrig) && player.parryCooldown == 0 && player.dashTimer == 0) {
						Novice::PlayAudio(ParrytriggeredSound, false, 0.5f);
						CancelAttack(player);
						player.parryTimer = 12;
						player.parryCooldown = 45;
					}

					// Step1以降で近接攻撃解禁
					if (tut.step >= 1 && (Novice::IsTriggerMouse(0) || padAtkTrig) && player.dashTimer == 0 && player.parryTimer == 0) {
						int adir = (boss.x + boss.w * 0.5f > player.x + player.w * 0.5f) ? 1 : -1;
						if (keys[DIK_A] || padLeftHeld) adir = -1;
						if (keys[DIK_D] || padRightHeld) adir = 1;

						bool canNext = player.atkHit && player.atkStep > 0 &&
							((!player.atkAir && player.atkStep < 8) || (player.atkAir && player.atkStep < 4)) &&
							(player.atkTimer <= 6 || player.comboWindow > 0);

						if (canNext) {
							StartAttack(player, player.atkAir, player.atkStep + 1, adir);
						}
						else if (player.atkTimer == 0 && player.comboWindow == 0) {
							if (player.onGround) StartAttack(player, false, 1, adir);
							else if (player.airComboLeft > 0) { player.airComboLeft--; StartAttack(player, true, 1, adir); }
						}
					}

					if (player.atkTimer > 0) {
						player.atkTimer--;
						if (player.atkTimer == 0) {
							if ((player.atkAir && player.atkHit && player.atkStep < 4) || (!player.atkAir && player.atkHit && player.atkStep < 8)) {
								player.comboWindow = 22;
							}
							else {
								player.atkStep = 0;
							}
						}
					}
					else if (player.comboWindow > 0) {
						player.comboWindow--;
						if (player.comboWindow == 0) player.atkStep = 0;
					}

					bool hover = (player.atkTimer > 0 && player.atkAir) || (player.comboWindow > 0);
					if (player.atkTimer > 0 && !player.atkAir) player.vx = 0.0f;
					else if (hover) player.vx *= 0.4f;

					bool dashing = player.dashTimer > 0;
					if (dashing) {
						player.vx = player.dashDir * 18.0f;
						player.vy = 0.0f;
						player.dashTimer--;
					}
					else if (hover) {
						player.vy = 0.0f;
					}

					player.x = Clamp(player.x + player.vx, 0.0f, kScreenW - player.w);
					float prevBottom = player.y + player.h;
					if (!dashing && !hover) player.vy += kGravity;
					if (player.vy > kMaxFall) player.vy = kMaxFall;
					player.y += player.vy;
					player.onGround = false;

					float landY;
					if (player.vy >= 0.0f && LandOnPlatform(platforms, kPlatformNum, player.x, player.w, prevBottom, player.y + player.h, &landY)) {
						player.y = landY - player.h;
						player.vy = 0.0f;
						player.onGround = true;
						player.jumpCount = 0;
						player.airDashLeft = 1;
						player.airComboLeft = 1;
						if (player.atkAir) CancelAttack(player);
					}
					if (player.invincible > 0) player.invincible--;

					// 近接攻撃ヒット判定
					if (player.atkTimer > 0 && player.atkTimer <= player.atkHi && player.atkTimer >= player.atkLo) {
						float ax, ay, aw, ah;
						MeleeBox(player, &ax, &ay, &aw, &ah);
						if (!player.atkHit && HitBox(ax, ay, aw, ah, boss.x, boss.y, boss.w, boss.h)) {
							player.atkHit = true;
							int dmg = boss.isBroken
								? static_cast<int>(player.atkDmg * 1.5f)
								: (player.atkDmg / 10);
							if (tut.step < 4 && boss.hp - dmg <= 300)
							{
								dmg = (boss.hp > 300) ? (boss.hp - 300) : 0;
							}
							boss.hp -= dmg;
							SpawnDamagePopup(popups, boss, dmg, boss.isBroken);
							boss.flash = 6;
							shake = 6;
							Novice::PlayAudio(boss.isBroken ? heavySound : lightSound, false, 0.7f);
							if (tut.step == 1) {
								tut.hitCount++;
							}
						}
					}

					// ステップごとの進行＆サンドバッグの弾発射
					if (tut.step == 0) {
						if (player.x >= 650.0f) {
							tut.step = 1;
							tut.isMsgOpen = true;
						}
					}
					else if (tut.step == 1) {
						if (tut.hitCount >= 3) {
							tut.step = 2;
							tut.isMsgOpen = true;
							tut.shotTimer = 40;
						}
					}
					else if (tut.step == 2) {
						// ダッシュ回避ステップ
						tut.shotTimer--;
						if (tut.shotTimer <= 0) {
							tut.shotTimer = 85;
							float bcx = boss.x + boss.w * 0.5f;
							float bcy = boss.y + boss.h * 0.5f;
							float pcx = player.x + player.w * 0.5f;
							float pcy = player.y + player.h * 0.5f;
							float aim = atan2f(pcy - bcy, pcx - bcx);
							FireAngle(ebullets, bcx, bcy, aim, 8.0f, 12.0f);
							jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
						}
						if (tut.dodgeCount >= 2) {
							for (int i = 0; i < kMaxEBullets; i++) ebullets[i].active = false;
							tut.step = 3;
							tut.isMsgOpen = true;
							tut.shotTimer = 40;
						}
					}
					else if (tut.step == 3) {
						// パリィステップ
						tut.shotTimer--;
						if (tut.shotTimer <= 0) {
							tut.shotTimer = 90;
							float bcx = boss.x + boss.w * 0.5f;
							float bcy = boss.y + boss.h * 0.5f;
							float pcx = player.x + player.w * 0.5f;
							float pcy = player.y + player.h * 0.5f;
							float aim = atan2f(pcy - bcy, pcx - bcx);
							FireAngle(ebullets, bcx, bcy, aim, 7.5f, 10.0f);
							jesseshotHandle = Novice::PlayAudio(jesseshotSound, false, 0.7f);
						}
						if (boss.isBroken) {
							for (int i = 0; i < kMaxEBullets; i++) ebullets[i].active = false;
							tut.step = 4;
							tut.isMsgOpen = true;
						}
					}
					else if (tut.step == 4)
					{
						boss.breakTimer = kBreakDuration;
						if (boss.hp <= 0) {
							boss.hp = 0;
							tut.step = 5;
							tut.isMsgOpen = true;
						}
					}

					// 弾の更新・パリィ判定
					for (int i = 0; i < kMaxEBullets; i++) {
						EBullet& b = ebullets[i];
						if (!b.active) continue;
						b.x += b.vx;
						b.y += b.vy;
						if (b.x < -60.0f || b.x > kScreenW + 60.0f || b.y < -60.0f || b.y > kScreenH + 60.0f) {
							b.active = false;
							continue;
						}
						if (b.reflected) {
							if (HitBox(b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f, boss.x, boss.y, boss.w, boss.h)) {
								b.active = false;
								DamageBossBreak(boss, 150, shake);
								jesseBreakHandle = Novice::PlayAudio(jesseBreakSound, false, 1.0f);
								boss.flash = 10;
							}
							continue;
						}
						if (player.parryTimer > 0 && HitBox(player.x - 24.0f, player.y - 24.0f, player.w + 48.0f, player.h + 48.0f, b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f)) {
							b.reflected = true;
							float ang = atan2f((boss.y + boss.h * 0.5f) - b.y, (boss.x + boss.w * 0.5f) - b.x);
							b.vx = cosf(ang) * 14.0f;
							b.vy = sinf(ang) * 14.0f;
							b.r = 14.0f;
							player.parryCooldown = 0;
							player.invincible = 20;
							player.parryFlash = 10;
							parryHandle = Novice::PlayAudio(parrySound, false, 0.8f);
							shake = 6;
						}
						else if (player.dashTimer > 0 &&
							HitBox(player.x, player.y, player.w, player.h, b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f)) {
							// ダッシュ中の無敵で弾をすり抜けたら回避カウント
							if (tut.step == 2) {
								tut.dodgeCount++;
								b.active = false; // 1発につき1回だけカウントするため消す
								player.parryFlash = 8; // 回避成功が分かるように白い輪を出す
							}
						}
						else if (player.invincible == 0 && player.dashTimer == 0 &&
							HitBox(player.x, player.y, player.w, player.h, b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f)) {
							b.active = false;
							player.invincible = 60;
							Novice::PlayAudio(hitSound, false, 1.0f);
						}
					}
				}
			}
		}
		//==================================================
		//アニメーション更新
		//==================================================
		// プレイヤー歩行アニメーション（1〜4枚目：index 0〜3 のループ）
		if (!isPaused)
		{
			if ((scene == kPlay || (scene == kTutorial && !tut.isMsgOpen)) && player.onGround && fabsf(player.vx) > 0.1f && player.atkTimer == 0) {
				playerWalkAnimTimer++;
				if (playerWalkAnimTimer >= kPlayerAnimSpeed) {
					playerWalkAnimTimer = 0;
					playerWalkAnimFrame = (playerWalkAnimFrame + 1) % kPlayerWalkFrameCount;
				}
			}
			else {
				playerWalkAnimFrame = 0;
				playerWalkAnimTimer = 0;
			}

			meteorAnimationTimer++;
			if (meteorAnimationTimer >= kMeteorAnimationSpeed) {
				meteorAnimationTimer = 0;
				meteorAnimationFrame++;
				if (meteorAnimationFrame >= 4) meteorAnimationFrame = 0;
			}
			jesseAnimTimer++;
			if (jesseAnimTimer >= kJesseAnimSpeed) {
				jesseAnimTimer = 0;
				jesseAnimFrame = (jesseAnimFrame + 1) % kJesseFrameCount;
			}
			batAnimTimer++;
			if (batAnimTimer >= kBatAnimSpeed) {
				batAnimTimer = 0;
				batAnimFrame = (batAnimFrame + 1) % kBatFrameCount;
			}
			stage2AnimTimer++;
			if (stage2AnimTimer >= kStage2AnimSpeed) {
				stage2AnimTimer = 0;
				stage2AnimFrame = (stage2AnimFrame + 1) % kStage2FrameCount;
			}

		}
		//==================================================
		//描画処理
		//==================================================

		// シェイクの時のために画面全体を暗くする背景
		Novice::DrawBox(0, 0, kScreenW, kScreenH, 0.0f, 0x1B1F3BFF, kFillModeSolid);

		if (shake > 0) {
			gShakeX = (rand() % 11) - 5;
			gShakeY = (rand() % 11) - 5;
		}
		else {
			gShakeX = gShakeY = 0;
		}

		// セレクト画面中は選択中のステージを描画
		int displayStage = (scene == kStageSelect) ? selectedStage : currentStage;
		int displayPlatformNum = (displayStage == 2) ? 1 : kPlatformNum;

		if (scene == kTutorial)
		{
			// チュートリアル用の背景
			Novice::DrawBox(0, 0, kScreenW, kScreenH, 0.0f, 0x3B341BFF, kFillModeSolid);
		}
		else if (scene != kTitle && displayStage == 0)
		{
			// ステージ1の背景
			Novice::DrawSprite(
				gShakeX,
				gShakeY,
				backGroundTexture,
				1.0f,
				1.0f,
				0.0f,
				0xFFFFFFFF
			);
		}
		else if (scene != kTitle && displayStage == 1)
		{
			// ステージ2の背景
			Novice::DrawSprite(
				gShakeX,
				gShakeY,
				stage2back,
				1.0f,
				1.0f,
				0.0f,
				0xFFFFFFFF
			);
		}
		else if (scene != kTitle && displayStage == 2)
		{
			// ステージ3の背景画像 + 浮遊粒子 + フェーズ2赤み
			Novice::DrawSprite(
				gShakeX,
				gShakeY,
				stage3BgTexture,
				1.0f,
				1.0f,
				0.0f,
				0xFFFFFFFF
			);

			for (int i = 0; i < 18; i++) {
				float sx = static_cast<float>((i * 97 + frame * ((i % 2 == 0) ? 1 : -1) / 2) % kScreenW);
				if (sx < 0.0f) sx += kScreenW;
				float sy = static_cast<float>(60 + ((i * 61) % 520)) + sinf(frame * 0.04f + i * 0.9f) * 14.0f;
				float sr = 2.0f + static_cast<float>(i % 3) * 1.5f;
				unsigned int starCol = (i % 2 == 0) ? 0xBB77FF66 : 0x55EEFF66;
				Novice::DrawEllipse(static_cast<int>(sx) + gShakeX, static_cast<int>(sy) + gShakeY, static_cast<int>(sr), static_cast<int>(sr), 0.0f, starCol, kFillModeSolid);
			}

			if (boss.phase == 2) {
				const unsigned int kStage3Phase2BaseTintAlpha = 32;
				unsigned int tintAlpha = kStage3Phase2BaseTintAlpha;
				if (stage3Phase2BgTintTimer > 0) {
					float tintRatio = static_cast<float>(stage3Phase2BgTintTimer) / static_cast<float>(kStage3Phase2BgTintDuration);
					tintAlpha += static_cast<unsigned int>(tintRatio * 68.0f);
				}
				Novice::DrawBox(0, 0, kScreenW, kScreenH, 0.0f, 0xFF222200 | tintAlpha, kFillModeSolid);
			}
		}
		else if (scene != kTitle)
		{
			// デフォルト背景
			Novice::DrawBox(0, 0, kScreenW, kScreenH, 0.0f, 0x1B1F3BFF, kFillModeSolid);
		}

		if (scene != kTitle) {
			for (int i = 0; i < displayPlatformNum; i++)
			{
				float h = (i == 0) ? (kScreenH - platforms[i].y) : 20.0f;

				if (scene == kTutorial) {
					// チュートリアル用の床
					Rect(platforms[i].x, platforms[i].y, platforms[i].w, h, (i == 0) ? 0x8A7528FF : 0xD4B83CFF);
				}
				else if (displayStage == 0 && i == 0)
				{
					Novice::DrawSprite(
						static_cast<int>(platforms[i].x) + gShakeX,
						static_cast<int>(platforms[i].y) + gShakeY,
						groundTexture,
						1.0f,
						1.0f,
						0.0f,
						0xFFFFFFFF
					);
				}
				else if (displayStage == 0 && i > 0) {
					Novice::DrawSprite(
						static_cast<int>(platforms[i].x) + gShakeX,
						static_cast<int>(platforms[i].y) + gShakeY,
						scaffoldTexture,
						1.0f,
						1.0f,
						0.0f,
						0xFFFFFFFF
					);
				}
				else if (displayStage == 2 && i == 0) {
					Novice::DrawSprite(
						static_cast<int>(platforms[i].x) + gShakeX,
						static_cast<int>(platforms[i].y) + gShakeY,
						stage3FloorTexture,
						1.0f,
						1.0f,
						0.0f,
						0xFFFFFFFF
					);
				}
				else {
					Rect(platforms[i].x, platforms[i].y, platforms[i].w, h, (i == 0) ? 0x3E6B48FF : 0x8B6B4AFF);
				}
			}
		}

		if (scene == kPlay || scene == kTutorial)
		{
			unsigned int bodyColor = 0;
			if (boss.type == 0) bodyColor = 0x33CC99FF;
			else if (boss.type == 1) bodyColor = 0xCC4433FF;
			else bodyColor = 0x9933CCFF;

			if (boss.isBroken) {
				bodyColor = ((boss.breakTimer / 5) % 2 == 0) ? 0xFFCC00FF : 0x888899FF;
			}
			if (boss.flash > 0) bodyColor = 0xFFFFFFFF;
			if (!boss.isBroken && boss.state == 4 && boss.flash == 0 && (boss.timer / 6) % 2 == 0) bodyColor = 0x66CCFFFF;

			float drawH = boss.h;
			float drawY = boss.y;
			if (boss.type != 0)
			{
				if (boss.isBroken) {
					float crouch = (boss.type == 2) ? 10.0f : 20.0f;
					drawH = boss.h - crouch;
					drawY = boss.y + crouch;
				}
			}
			if (boss.type == 0 && boss.repelEffectTimer > 0) {
				int totalFrames = 25;
				int elapsed = totalFrames - boss.repelEffectTimer;
				float radius = elapsed * 8.0f;
				unsigned int alpha = static_cast<unsigned int>((boss.repelEffectTimer / static_cast<float>(totalFrames)) * 170.0f);
				unsigned int color = 0x88CCFF00 | alpha;
				Circle(boss.repelEffectX, boss.repelEffectY, radius, color);
			}
			if (boss.type == 0 && !boss.isBroken && boss.hitCount >= 7) {
				float centerX = boss.x + boss.w * 0.5f;
				float centerY = boss.y + boss.h * 0.5f;
				int level = boss.hitCount - 6;
				float warnRadius = 40.0f + level * 15.0f + (frame % 6) * 2.0f;
				unsigned int warnAlpha = 0x30 + level * 0x20;
				Circle(centerX, centerY, warnRadius, 0xFF332200 | warnAlpha);
			}
			if (!boss.hidden)
			{
				if (scene == kTutorial)
				{
					unsigned int bagColor = 0xFFFFFFFF;
					if (boss.flash > 0) bagColor = 0xFF8888FF;
					else if (boss.isBroken) bagColor = 0xFFCC00FF;

					Novice::DrawSprite(
						static_cast<int>(boss.x) + gShakeX,
						static_cast<int>(boss.y) + gShakeY,
						punchingBagTexture,
						1.0f,
						1.0f,
						0.0f,
						bagColor
					);
				}
				else if (boss.type == 0)
				{
					int currentTex = 0;
					int frameW = kJesseFrameWidth;
					int drawFrame = jesseAnimFrame;

					if (boss.isDying) {
						currentTex = (boss.dir == 1) ? jessegottakendownLeftTexture : jessegottakendownRightTexture;
						frameW = 96;
						drawFrame = boss.dieTimer / 10;
						if (drawFrame >= kJesseFrameCount) {
							drawFrame = kJesseFrameCount - 1;
						}
					}
					else if (introTimer > 0)
					{
						currentTex = (boss.dir == 1) ? jesseChargeAttackRightTexture : jesseChargeAttackLeftTexture;
						const int kAnimStartTimer = 90;
						const int kWaitAfterAnim = 60;

						if (introTimer >= kAnimStartTimer)
						{
							// アニメーション開始前0コマ目で待機
							drawFrame = 0;
						}
						else if (introTimer > kWaitAfterAnim)
						{
							// 90 〜 60 の間で1から3コマ目を再生
							int animDuration = kAnimStartTimer - kWaitAfterAnim;
							int elapsed = kAnimStartTimer - introTimer;
							drawFrame = 1 + (elapsed * (kJesseFrameCount - 1)) / animDuration;
							if (drawFrame >= kJesseFrameCount) {
								drawFrame = kJesseFrameCount - 1;
							}
						}
						else
						{
							// 残り60フレーム止めて間を作る
							drawFrame = kJesseFrameCount - 1;
						}
					}
					else if (boss.isBroken)
					{
						currentTex = (boss.dir == 1) ? jesseBreakRightTexture : jesseBreakLeftTexture;
					}
					else if (boss.repelEffectTimer > 0)
					{
						currentTex = (boss.dir == 1) ? jesseblowoffRightTexture : jesseblowoffLeftTexture;
					}
					else if (boss.state == 3) {
						currentTex = (boss.dir == 1) ? jesseChargeAttackRightTexture : jesseChargeAttackLeftTexture;
					}
					else if (boss.state == 0) {
						currentTex = (boss.dir == 1) ? jesseWalkRightTexture : jesseWalkLeftTexture;
					}
					else {
						currentTex = (boss.dir == 1) ? jesseConsecutiveattacksRightTexture : jesseConsecutiveAttacksLeftTexture;
					}

					unsigned int spriteColor = 0xFFFFFFFF;
					if (boss.flash > 0) {
						spriteColor = 0xFF8888FF;
					}
					else if (boss.isBroken) {
						spriteColor = ((boss.breakTimer / 5) % 2 == 0) ? 0xFFCC00FF : 0x888899FF;
					}
					else if (boss.state == 3) {
						spriteColor = 0xDD99FFFF;
					}

					float scaleY = drawH / boss.h;

					if (!boss.isDying && !boss.isBroken && boss.state == 3) {
						if (boss.timer > 40) {
							drawFrame = 0;
						}
						else {
							drawFrame = 1 + (jesseAnimFrame % 3);
						}
					}
					Novice::DrawSpriteRect(
						static_cast<int>(boss.x + (boss.w - frameW) * 0.5f) + gShakeX,
						static_cast<int>(drawY) + gShakeY,
						drawFrame * frameW,
						0,
						frameW,
						kJesseFrameHeight,
						currentTex,
						1.0f / static_cast<float>(kJesseFrameCount),
						scaleY,
						0.0f,
						spriteColor
					);
				}

				else if (boss.type == 2) {
					// ステージ3ボス専用スプライト描画（左右別シート・1コマ 128x92）
					// 待機(1)->index 0 / 浮遊(1〜4)->index 0〜3 / ダウン(5)->index 4 / 突撃横(6)->index 5 / 突撃下(7)->index 6
					int boss3FrameIndex = 0;

					if (boss.isBroken) {
						boss3FrameIndex = 4; // ダウン(5)
					}
					else if (boss.state == 1 && boss.currentPattern == 1 && boss.subState == 2) {
						boss3FrameIndex = 6; // 突撃下(7)
					}
					else if (boss.state == 1 && boss.currentPattern == 0 && boss.subState == 2) {
						boss3FrameIndex = 5; // 突撃横(6)
					}
					else if (boss.state == 0 && fabsf((boss.y + boss.h) - groundY) < 1.0f) {
						boss3FrameIndex = 0; // 待機(1)
					}
					else {
						boss3FrameIndex = boss3FloatAnimFrame; // 浮遊(1〜4) ループ
					}

					int boss3Tex = (boss.dir == 1) ? boss3RightSheetTexture : boss3LeftSheetTexture;

					// 横は当たり判定の中心に128pxを合わせ、縦は足元(boss.y + boss.h)に92pxの下端を合わせる
					float boss3DrawX = (boss.x + boss.w * 0.5f) - kBoss3FrameWidth * 0.5f;
					float boss3DrawY = (boss.y + boss.h) - kBoss3FrameHeight;

					float rx = ReverseX(boss3DrawX, static_cast<float>(kBoss3FrameWidth));
					float ry = isScreenReversey ? ReverseY(boss3DrawY, static_cast<float>(kBoss3FrameHeight)) : boss3DrawY;

					bool isTimeStopPrepWhiteFlash = (boss.state == 1 && boss.currentPattern >= 7 && boss.currentPattern <= 10 &&
						boss.timeStopPrepTimer > 0 && boss.timeStopPrepTimer < 60 && ((boss.timeStopPrepTimer / 4) % 2 == 0));

					unsigned int boss3Color = 0xFFFFFFFF;
					if (isTimeStopPrepWhiteFlash || boss.flash > 0) {
						boss3Color = 0xFFFFFFFF;
					}
					else if (boss.isDying) {
						float dieRatio = Clamp(boss.dieTimer / 110.0f, 0.0f, 1.0f);
						unsigned int dieAlpha = static_cast<unsigned int>((1.0f - dieRatio) * 255.0f);
						boss3Color = (boss.dieTimer % 4 < 2) ? (0xFFFFFF00 | dieAlpha) : (0xCC66FF00 | dieAlpha);
					}
					else if (boss.isBroken) {
						boss3Color = ((boss.breakTimer / 5) % 2 == 0) ? 0xFFCC00FF : 0x888899FF;
					}

					Novice::DrawSpriteRect(
						static_cast<int>(rx) + gShakeX,
						static_cast<int>(ry) + gShakeY,
						boss3FrameIndex * kBoss3FrameWidth,
						0,
						kBoss3FrameWidth,
						kBoss3FrameHeight,
						boss3Tex,
						1.0f / static_cast<float>(kBoss3FrameCount),
						1.0f,
						0.0f,
						boss3Color
					);

					if (isTimeStopPrepWhiteFlash) {
						float glowCx = boss.x + boss.w * 0.5f;
						float glowCy = boss.y + boss.h * 0.5f;
						Circle(glowCx, glowCy, 56.0f, 0xFFFFFF66);
						Circle(glowCx, glowCy, 32.0f, 0xFFFFFFCC);
					}
				}
				else if (boss.type == 1) {
					// ステージ2ボスの画像選択
					int stage2Tex = stage2bossRwork;
					bool flipX = false;
					unsigned int drawColor = 0xFFFFFFFF;

					int frameW = kStage2FrameWidth;
					int frameH = kStage2FrameHeight;
					int frameCount = kStage2FrameCount;

					// 撃破中（isDying）
					if (boss.isDying) {
						if (isScreenReversex) {
							stage2Tex = (boss.dir == 1)
								? stage2reversRbossDeath
								: stage2reversLbossDeath;
							frameCount = 6;
							frameW = 640 / 6;
							frameH = 96;
						}
						else {
							stage2Tex = stage2bossDeath;
							frameCount = 4;
							frameW = 512 / 4;
							frameH = 48;
						}

						float dieRatio = Clamp(boss.dieTimer / 110.0f, 0.0f, 1.0f);
						unsigned int dieAlpha = static_cast<unsigned int>((1.0f - dieRatio) * 255.0f);
						drawColor = (boss.dieTimer % 4 < 2) ? (0xFFFFFF00 | dieAlpha) : (0xCC66FF00 | dieAlpha);
					}
					// リバース状態のブレイク時のみ
					else if (isScreenReversex && boss.isBroken) {
						stage2Tex = (boss.dir == 1)
							? stage2reversRbossDeath
							: stage2reversLbossDeath;
						frameCount = 6;
						frameW = 640 / 6;
						frameH = 96;
					}
					// 撃破・ブレイク中（それ以外）
					else if (boss.isBroken) {
						if (isScreenReversex) {
							stage2Tex = (boss.dir == 1)
								? stage2reversRbossDeath
								: stage2reversLbossDeath;
						}
						else {
							stage2Tex = stage2bossDeath;
						}
					}
					// リバース攻撃中
					else if (boss.state == 6) {
						stage2Tex = stage2bossReversedatteck;
					}
					// 反転後の通常状態
					else if (isScreenReversex) {
						stage2Tex = (boss.dir == 1)
							? stage2bossReversedRwork
							: stage2bossReversedLwork;
					}
					// 通常時の攻撃
					else if (boss.state == 2 || boss.state == 4) {
						stage2Tex = (boss.dir == 1)
							? stage2bossRatteck
							: stage2bossLatteck;
					}
					// チャージ・リバース前の溜め
					else if (boss.state == 3 || boss.state == 5) {
						stage2Tex = stage2bosschange;
					}
					// 通常待機・歩行（添付の 256x96 / 4コマ画像を歩行に使う場合）
					else {
						stage2Tex = (boss.dir == 1) ? stage2bossRwork : stage2bossLwork;
						flipX = false; // 画像自体が左右別なら反転フラグはオフでOK
					}

					// 現在のコマ番号
					int drawFrame = 0;
					if (boss.isDying) {
						drawFrame = boss.dieTimer / 8;
						if (drawFrame >= frameCount) {
							drawFrame = frameCount - 1;
						}
					}
					else {
						bool isWalking = (!boss.isBroken && boss.state != 2 && boss.state != 3 && boss.state != 4 && boss.state != 5 && boss.state != 6);
						drawFrame = isWalking ? stage2AnimFrame : 0;
					}

					// 当たり判定(140x140)の足元・中心に合わせて描画
					float spriteDrawX = boss.x + (boss.w - frameW) * 0.5f;
					float spriteDrawY = (drawY + drawH) - frameH;

					float rx = ReverseX(spriteDrawX, static_cast<float>(frameW));
					float ry = ReverseY(spriteDrawY, static_cast<float>(frameH));

					float rot = 0.0f;
					if (isScreenReversex && isScreenReversey) {
						rot = kPi;
						rx += static_cast<float>(frameW);
						ry += static_cast<float>(frameH);
					}
					else {
						ry = spriteDrawY;
					}

					float uvW = 1.0f / static_cast<float>(frameCount);
					if (flipX) {
						uvW = -uvW;
						rx += static_cast<float>(frameW);
					}

					Novice::DrawSpriteRect(
						static_cast<int>(rx) + gShakeX,
						static_cast<int>(ry) + gShakeY,
						drawFrame * frameW,
						0,
						frameW,
						frameH,
						stage2Tex,
						uvW,
						1.0f,
						rot,
						drawColor
					);
					}
			}

						
			//ステージ１のエネミー登場時のコウモリ描画
			for (int i = 0; i < kMaxIntroBats; i++)
			{
				if (!introBats[i].active) continue;
				int jitterX = (introTimer >= 120) ? ((rand() % 7) - 3) : 0;
				int jitterY = (introTimer >= 120) ? ((rand() % 7) - 3) : 0;
				Novice::DrawSpriteRect(
					static_cast<int>(introBats[i].x - kBatFrameWidth * 0.5f) + gShakeX + jitterX,
					static_cast<int>(introBats[i].y - kBatFrameHeight * 0.5f) + gShakeY + jitterY,
					batAnimFrame * kBatFrameWidth,
					0,
					kBatFrameWidth,
					kBatFrameHeight,
					batTexture,
					1.0f / static_cast<float>(kBatFrameCount),
					1.0f,
					0.0f,
					0xFFFFFFFF
				);
			}
			//登場フィニッシュのパーティクルと魔力リング描画
			if (introRingTimer > 0) {
				float bcx = boss.x + boss.w * 0.5f;
				float bcy = (currentStage == 2) ? (groundY - 12.0f) : (boss.y + boss.h * 0.5f);
				float progress = 1.0f - (introRingTimer / 30.0f);
				unsigned int ringAlpha = static_cast<unsigned int>((1.0f - progress) * 180.0f);
				unsigned int ringCol = (currentStage == 2) ? (0xBB55FF00 | ringAlpha) : (0xAA55FF00 | ringAlpha);
				Circle(bcx, bcy, 20.0f + progress * 105.0f, ringCol);
			}
			for (int i = 0; i < kMaxIntroParticles; i++) {
				const IntroParticle& p = introParticles[i];
				if (p.timer <= 0) continue;
				float ratio = static_cast<float>(p.timer) / static_cast<float>(p.maxTimer);
				unsigned int alpha = static_cast<unsigned int>(ratio * 240.0f);
				Circle(p.x, p.y, p.size * ratio, p.color | alpha);
				Circle(p.x, p.y, p.size * ratio * 0.45f, 0xFFFFFF00 | alpha);
			}

			if (boss.isBroken)
			{
				PrintfCenter(static_cast<int>(boss.x + boss.w * 0.5f), static_cast<int>(drawY - 55.0f), "BREAK!!");
			}
			else if (boss.type == 0 && boss.repelEffectTimer > 0)
			{
				float centerX = boss.x + boss.w * 0.5f;
				PrintfCenter(static_cast<int>(centerX), static_cast<int>(boss.y - 45.0f), "ハナレテ！");
			}
			else if (boss.type == 0 && (boss.state == 1 || boss.state == 2)) {
				float centerX = boss.x + boss.w * 0.5f;
				float muzzleX = centerX + boss.dir * 24.0f;
				float muzzleY = boss.y + boss.h * 0.5f - 15.0f;
				if (boss.state == 1) {
					PrintfCenter(static_cast<int>(centerX), static_cast<int>(boss.y - 45.0f), "レンシャ！");
				}
				else {
					PrintfCenter(static_cast<int>(centerX), static_cast<int>(boss.y - 45.0f), "カクサン！");
				}
				bool isAiming = (boss.state == 1 && boss.timer > 45) || (boss.state == 2 && boss.timer > 35);
				if (isAiming) {
					int wayCount = (boss.state == 2) ? 1 : 0;
					for (int i = -wayCount; i <= wayCount; i++) {
						float rayAng = boss.aimAngle + i * 0.2f;
						float endX = muzzleX + cosf(rayAng) * 1400.0f;
						float endY = muzzleY + sinf(rayAng) * 1400.0f;
						Novice::DrawLine(
							static_cast<int>(muzzleX) + gShakeX,
							static_cast<int>(muzzleY) + gShakeY,
							static_cast<int>(endX) + gShakeX,
							static_cast<int>(endY) + gShakeY,
							0xFF3344AA
						);
					}
				}

				if (boss.muzzleFlashTimer > 0) {
					float flashR = boss.muzzleFlashTimer * 3.5f;
					Circle(muzzleX, muzzleY, flashR, 0xFFEE55CC);
					Circle(muzzleX, muzzleY, flashR * 0.5f, 0xFFFFFFFF);
				}
			}
			else if (boss.type == 0 && boss.state == 3) {
				float centerX = boss.x + boss.w * 0.5f;
				float centerY = boss.y + boss.h * 0.5f;
				float effectSize = 60.0f + (frame % 20) * 2.0f;
				Circle(centerX, centerY, effectSize, 0xAA66FF55);
				PrintfCenter(static_cast<int>(centerX), static_cast<int>(boss.y - 45.0f), "メテオコウゲキ！");
				const int kCaveatW = 256;
				const int kCaveatY = 90;
				if (boss.timer > 40 && (frame / 6) % 2 == 0)
				{
					for (int i = 0; i < 3; i++) {
						int cx = (kScreenW / 4) * (i + 1) - (kCaveatW / 2);
						Novice::DrawSprite(
							cx + gShakeX,
							kCaveatY + gShakeY,
							caveatTexture,
							1.0f,
							1.0f,
							0.0f,
							0xFFFFFFFF
						);
					}
				}
			}

			for (int i = 0; i < kMaxLasers; i++) {
				const Laser& lz = lasers[i];
				if (!lz.active) continue;

				if (lz.warnTimer > 0) {
					Novice::DrawLine(
						static_cast<int>(lz.x1) + gShakeX, static_cast<int>(lz.y1) + gShakeY,
						static_cast<int>(lz.x2) + gShakeX, static_cast<int>(lz.y2) + gShakeY,
						0xFF448888
					);
				}
				else {
					bool isTransparent = (lz.airPhaseThrough && !player.onGround);
					unsigned int outerCol = isTransparent ? 0xFF336633 : 0xFF2255DD;
					unsigned int innerCol = isTransparent ? 0xFFFFFF44 : 0xFFFFFFFF;

					if (fabsf(lz.x1 - lz.x2) < 1.0f) {
						float topY = (lz.y1 < lz.y2) ? lz.y1 : lz.y2;
						float botY = (lz.y1 < lz.y2) ? lz.y2 : lz.y1;
						Rect(lz.x1 - lz.width * 0.5f, topY, lz.width, botY - topY, outerCol);
						Rect(lz.x1 - lz.width * 0.25f, topY, lz.width * 0.5f, botY - topY, innerCol);
					}
					else {
						float dx = lz.x2 - lz.x1;
						float dy = lz.y2 - lz.y1;
						float len = sqrtf(dx * dx + dy * dy);
						if (len > 0.0f) {
							float nx = -dy / len;
							float ny = dx / len;
							int halfW = static_cast<int>(lz.width * 0.5f);
							for (int w = -halfW; w <= halfW; w++) {
								unsigned int col = (abs(w) <= halfW / 2) ? innerCol : outerCol;
								Novice::DrawLine(
									static_cast<int>(lz.x1 + nx * w) + gShakeX, static_cast<int>(lz.y1 + ny * w) + gShakeY,
									static_cast<int>(lz.x2 + nx * w) + gShakeX, static_cast<int>(lz.y2 + ny * w) + gShakeY,
									col
								);
							}
						}
					}
				}
			}

			for (int i = 0; i < kMaxEBullets; i++) {
				const EBullet& b = ebullets[i];
				if (!b.active) continue;
				if (b.reflected) {
					Circle(b.x, b.y, b.r, 0x66FFFFFF);
					Circle(b.x, b.y, b.r * 0.5f, 0xFFFFFFFF);
				}
				else if (b.meteor)
				{
					int tex = b.rareMeteor ? rareMeteorTexture : meteorTexture;
					Novice::DrawSpriteRect(
						static_cast<int>(b.x - kMeteorFrameWidth * 0.5f) + gShakeX,
						static_cast<int>(b.y - kMeteorFrameHeight * 0.5f) + gShakeY,
						meteorAnimationFrame * kMeteorFrameWidth,
						0,
						kMeteorFrameWidth,
						kMeteorFrameHeight,
						tex,
						1.0f / 4.0f,
						1.0f,
						0.0f,
						0xFFFFFFFF
					);
				}
				else if (boss.type == 2) {
					if (b.unparryable) {
						Circle(b.x, b.y, b.r, 0xFF2266FF);
						Circle(b.x, b.y, b.r * 0.5f, 0x440022FF);
					}
					else {
						Circle(b.x, b.y, b.r, 0x33EEFFFF);
						Circle(b.x, b.y, b.r * 0.5f, 0xFFFFFFFF);
					}
				}
				else
				{
					Circle(b.x, b.y, b.r, boss.type == 0 ? 0xFF55AAFF : 0xFF8800FF);
					Circle(b.x, b.y, b.r * 0.5f, 0xFFFFFFFF);
				}
			}

			// ==================================================
			// プレイヤー描画（左右シート・128x92・6コマ構成）
			// 1枚目(0): 通常 / 1〜4枚目(0〜3): 歩行ループ / 5〜6枚目(4〜5): 攻撃
			// ==================================================
			int playerTex = (player.dir == 1) ? rightPlayerSheetTexture : leftPlayerSheetTexture;
			int playerFrameIndex = 0;

			if (player.atkTimer > 0) {
				// 5〜6枚目（インデックス 4, 5）を攻撃モーションに使用
				playerFrameIndex = (player.atkStep % 2 == 0) ? 5 : 4;
			}
			else if (player.onGround && fabsf(player.vx) > 0.1f) {
				// 1〜4枚目（インデックス 0〜3）を歩行ループに使用
				playerFrameIndex = playerWalkAnimFrame;
			}
			else {
				// 1枚目（インデックス 0）を通常状態に使用
				playerFrameIndex = 0;
			}

			unsigned int playerColor = 0xFFFFFFFF;
			if (player.dashTimer > 0) {
				playerColor = 0xAAEEFFFF;
			}

			float spriteDrawX = player.x + (player.w - kPlayerFrameWidth) * 0.5f;
			float spriteDrawY = player.y + player.h - kPlayerFrameHeight;

			float rx = ReverseX(spriteDrawX, static_cast<float>(kPlayerFrameWidth));
			float ry = ReverseY(spriteDrawY, static_cast<float>(kPlayerFrameHeight));

			// 上下左右反転時は180度回転させる（左上基準で回転するため幅・高さ分ずらす）
			float playerRotation = 0.0f;
			if (isScreenReversex && isScreenReversey) {
				playerRotation = kPi;
				rx += static_cast<float>(kPlayerFrameWidth);
				ry += static_cast<float>(kPlayerFrameHeight);
			}
			else {
				ry = spriteDrawY;
			}

			if (player.dashTimer > 0) {
				for (int i = 1; i <= 3; i++) {
					float afterX = ReverseX(spriteDrawX - player.dashDir * i * 18.0f, static_cast<float>(kPlayerFrameWidth));
					if (isScreenReversex && isScreenReversey) {
						afterX += static_cast<float>(kPlayerFrameWidth);
					}
					Novice::DrawSpriteRect(
						static_cast<int>(afterX) + gShakeX,
						static_cast<int>(ry) + gShakeY,
						playerFrameIndex * kPlayerFrameWidth,
						0,
						kPlayerFrameWidth,
						kPlayerFrameHeight,
						playerTex,
						1.0f / 6.0f,
						1.0f,
						playerRotation,
						0x4AA8FF40
					);
				}
			}

			// 敗北演出中はプレイヤー本体を描画せず、散乱パーティクルと赤フラッシュを出す
			if (isGameOverTransition) {
				if (gameOverTimer <= 15) {
					// 最初の15フレームはダメージ赤フラッシュ
					unsigned int redAlpha = static_cast<unsigned int>((1.0f - gameOverTimer / 15.0f) * 160.0f);
					Novice::DrawBox(0, 0, kScreenW, kScreenH, 0.0f, 0xFF223300 | redAlpha, kFillModeSolid);
				}
				else {
					// 光の粒が飛び散る描画
					float lifeRatio = 1.0f - Clamp((gameOverTimer - 15) / 65.0f, 0.0f, 1.0f);
					unsigned int pAlpha = static_cast<unsigned int>(lifeRatio * 255.0f);
					for (int i = 0; i < kMaxDeathParticles; i++) {
						unsigned int col = (deathParticles[i].color & 0xFFFFFF00) | pAlpha;
						Circle(deathParticles[i].x, deathParticles[i].y, deathParticles[i].size * lifeRatio, col);
					}
				}
			}
			else if (!(player.invincible > 0 && (player.invincible / 4) % 2 == 0)) {
				Novice::DrawSpriteRect(
					static_cast<int>(rx) + gShakeX,
					static_cast<int>(ry) + gShakeY,
					playerFrameIndex * kPlayerFrameWidth,
					0,
					kPlayerFrameWidth,
					kPlayerFrameHeight,
					playerTex,
					1.0f / 6.0f,
					1.0f,
					playerRotation,
					playerColor
				);
			}

			// ==================================================
			// プレイヤー斬撃描画（td1_2_slash-Sheet.png・1コマ 90x82 × 5コマ）
			// ==================================================
			if (player.atkTimer > 0 && player.atkTimer <= player.atkHi && player.atkTimer >= player.atkLo) {
				float sx, sy, sw, sh;
				MeleeBox(player, &sx, &sy, &sw, &sh);

				int activeSpan = (player.atkHi - player.atkLo) + 1;
				if (activeSpan < 1) activeSpan = 1;
				int elapsedAtk = player.atkHi - player.atkTimer;
				int slashFrameIndex = (elapsedAtk * kSlashFrameCount) / activeSpan;
				if (slashFrameIndex < 0) slashFrameIndex = 0;
				if (slashFrameIndex >= kSlashFrameCount) slashFrameIndex = kSlashFrameCount - 1;

				bool fin = (!player.atkAir && player.atkStep == 8) || (player.atkAir && player.atkStep == 4);
				float scaleX = sw / static_cast<float>(kSlashFrameWidth);
				float scaleY = sh / static_cast<float>(kSlashFrameHeight);
				if (fin) {
					scaleX *= 1.15f;
					scaleY *= 1.15f;
				}

				float scaledW = kSlashFrameWidth * scaleX;
				float scaledH = kSlashFrameHeight * scaleY;
				float slashDrawX = sx + (sw - scaledW) * 0.5f;
				float slashDrawY = sy + (sh - scaledH) * 0.5f;

				float srx = ReverseX(slashDrawX, scaledW);
				float sry = ReverseY(slashDrawY, scaledH);
				float slashRotation = 0.0f;

				if (isScreenReversex && isScreenReversey) {
					slashRotation = kPi;
					srx += scaledW;
					sry += scaledH;
				}
				else {
					sry = slashDrawY;
				}

				if (player.dir == -1) {
					if (isScreenReversex && isScreenReversey) {
						srx -= scaledW;
					}
					else {
						srx += scaledW;
					}
				}

				unsigned int slashColor = fin ? 0xFFDD88FF : (player.atkAir ? 0xAADDFFFF : 0xFFFFFFFF);

				Novice::DrawSpriteRect(
					static_cast<int>(srx) + gShakeX,
					static_cast<int>(sry) + gShakeY,
					slashFrameIndex * kSlashFrameWidth,
					0,
					kSlashFrameWidth,
					kSlashFrameHeight,
					slashSheetTexture,
					(1.0f / static_cast<float>(kSlashFrameCount)) * (player.dir == -1 ? -1.0f : 1.0f),
					1.0f,
					slashRotation,
					slashColor
				);
			}

			float pcx2 = player.x + player.w * 0.5f;
			float pcy2 = player.y + player.h * 0.5f;
			if (player.parryTimer > 0)
			{
				Circle(pcx2, pcy2, 46.0f, 0x66FFFF80);
			}
			if (player.parryFlash > 0)
			{
				Circle(pcx2, pcy2, 50.0f + (10 - player.parryFlash) * 5.0f, 0xFFFFFF60);
			}

			for (int i = 0; i < kMaxDamagePopups; i++) {
				const DamagePopup& d = popups[i];
				if (d.timer <= 0) continue;
				int rise = kDamagePopupFrames - d.timer;
				unsigned int alpha = (d.timer > 15) ? 255u : static_cast<unsigned int>(d.timer * 255 / 15);
				char buf[16];
				snprintf(buf, sizeof(buf), "%d", d.damage);
				int tx = static_cast<int>(d.x) - GetFont().Width(buf) / 2;
				int ty = static_cast<int>(d.y) - rise;
				unsigned int baseColor = d.isCritical ? 0xFFEE33u : 0xFF3030u;
				GetFont().Draw(tx + 2, ty + 2, buf, alpha);
				GetFont().Draw(tx, ty, buf, (baseColor << 8) | alpha);
			}

			// ==================================================
			// 左上HUD（体力・タイマーの拡大＆強調表示）
			// ==================================================
			// 半透明の背景パネル
			Novice::DrawBox(12, 8, 250, 108, 0.0f, 0x00000088, kFillModeSolid);
			Novice::DrawBox(12, 8, 250, 108, 0.0f, 0xFFFFFF55, kFillModeWireFrame);
			//PLAYERを太字風に拡大強調
			GetFont().Printf(22, 14, "PLAYER");
			GetFont().Printf(23, 14, "PLAYER");
			GetFont().Printf(22, 15, "PLAYER");
			// 体力バーを大きくする
			for (int i = 0; i < kPlayerMaxHp; i++) {
				int hpX = 22 + i * 44;
				int hpY = 46;
				int hpW = 36;
				int hpH = 24;
				Novice::DrawBox(hpX, hpY, hpW, hpH, 0.0f, (i < player.hp) ? 0xFF5577FF : 0x444444AA, kFillModeSolid);
				Novice::DrawBox(hpX, hpY, hpW, hpH, 0.0f, 0xFFFFFFFF, kFillModeWireFrame);
			}
			//TIMEを太字風に拡大強調
			GetFont().Printf(22, 80, "TIME: %.1f", playFrames / 60.0f);
			GetFont().Printf(23, 80, "TIME: %.1f", playFrames / 60.0f);
			GetFont().Printf(22, 81, "TIME: %.1f", playFrames / 60.0f);
			// 戦闘中の右上にポーズ案内を表示
			if (scene == kPlay && !isPaused && clearBannerTimer == 0) {
				const char* pauseHint = "START / ESC : ポーズ";
				GetFont().Printf(kScreenW - GetFont().Width(pauseHint) - 20, 15, "%s", pauseHint);
			}

			// 登場演出中はボスHPを表示しない
			bool showBossHud = !(introTimer > 0) && (clearBannerTimer == 0);
			if (showBossHud) {
				float hudRatio = 1.0f;
				int slideOffsetY = 0;
				unsigned int hudAlpha = 0xFF;

				if ((currentStage == 0 || currentStage == 2) && playFrames < 30) {
					float t = playFrames / 30.0f;
					hudRatio = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
					slideOffsetY = static_cast<int>(-30.0f * (1.0f - hudRatio));
					hudAlpha = static_cast<unsigned int>(255.0f * hudRatio);
				}

				const char* bossNames[3] = { "Jesse", "CRUSHER BOSS", "WIZARD BOSS" };
				PrintfCenter(640, 6 + slideOffsetY, "STAGE %d : %s", currentStage + 1, bossNames[currentStage]);

				// HPバー背景
				Novice::DrawBox(440, 36 + slideOffsetY, 400, 18, 0.0f, 0x44444400 | hudAlpha, kFillModeSolid);

				int hpW = static_cast<int>((400 * boss.hp / boss.maxHp) * hudRatio);
				unsigned int hpColor = ((currentStage == 0 || currentStage == 2) && playFrames < 30)
					? (0xFF666600 | hudAlpha)
					: (0xE0303000 | hudAlpha);
				Novice::DrawBox(440, 36 + slideOffsetY, hpW, 18, 0.0f, hpColor, kFillModeSolid);
				Novice::DrawBox(440, 36 + slideOffsetY, 400, 18, 0.0f, 0xFFFFFF00 | hudAlpha, kFillModeWireFrame);

				// ブレイクゲージ
				int targetBreakW = boss.isBroken
					? (400 * boss.breakTimer / kBreakDuration)
					: (400 * boss.breakGauge / boss.maxBreakGauge);
				int breakW = static_cast<int>(targetBreakW * hudRatio);
				unsigned int breakColor = boss.isBroken
					? (0x44EEFF00 | hudAlpha)
					: (0xFFCC2200 | hudAlpha);
				Novice::DrawBox(440, 58 + slideOffsetY, 400, 10, 0.0f, 0x33333300 | hudAlpha, kFillModeSolid);
				Novice::DrawBox(440, 58 + slideOffsetY, breakW, 10, 0.0f, breakColor, kFillModeSolid);
				Novice::DrawBox(440, 58 + slideOffsetY, 400, 10, 0.0f, 0xCCCCCC00 | hudAlpha, kFillModeWireFrame);
			}

			if ((boss.type == 0 || boss.type == 2) && boss.isDying)
			{
				float bcx = boss.x + boss.w * 0.5f;
				float bcy = boss.y + boss.h * 0.5f;

				if (hitStopTimer > 0) {
					unsigned int flashAlpha = static_cast<unsigned int>((hitStopTimer / 15.0f) * 210.0f);
					Novice::DrawBox(0, 0, kScreenW, kScreenH, 0.0f, 0xFFFFFF00 | flashAlpha, kFillModeSolid);
				}

				if (hitStopTimer == 0 && boss.dieTimer < 45) {
					float progress = boss.dieTimer / 45.0f;
					unsigned int ringAlpha = static_cast<unsigned int>((1.0f - progress) * 200.0f);
					unsigned int ringColor = (boss.type == 2) ? (0xBB55FF00 | ringAlpha) : (0xFF448800 | ringAlpha);
					Circle(bcx, bcy, boss.dieTimer * 18.0f, ringColor);

					if (boss.dieTimer < 25) {
						float innerProgress = boss.dieTimer / 25.0f;
						unsigned int innerAlpha = static_cast<unsigned int>((1.0f - innerProgress) * 220.0f);
						Circle(bcx, bcy, boss.dieTimer * 12.0f, 0xFFFFFF00 | innerAlpha);
					}
				}
			}
		}
		if (scene == kTutorial)
		{
			// 右上にスキップ案内を黄色く点滅表示
			if ((frame / 15) % 2 == 0) {
				const char* skipHint = "ESC / START : チュートリアルをSKIP";
				GetFont().Draw(kScreenW - GetFont().Width(skipHint) - 20, 15, skipHint, 0xFFEE33FF);
			}

			const char* goalTexts[6] =
			{
				"モクヒョウ: サンドバッグニ チカヅコウ (Lスティック / A・D)",
				"モクヒョウ: Xボタン / ヒダリクリックデ 3カイ コウゲキ！",
				"モクヒョウ: Bボタン / LSHIFT ダッシュデ タマヲ 2カイ カイヒ！",
				"モクヒョウ: LB・RB / ミギクリックデ タマヲ パリィ！",
				"モクヒョウ: ブレイクチュウニ タオソウ！",
				"チュートリアル カンリョウ！"
			};
			PrintfCenter(640, 95, "%s", goalTexts[tut.step]);

			// 説明ウィンドウ表示
			if (tut.isMsgOpen) {
				Novice::DrawBox(240, 200, 800, 260, 0.0f, 0x000000DD, kFillModeSolid);
				Novice::DrawBox(240, 200, 800, 260, 0.0f, 0xFFCC22FF, kFillModeWireFrame);

				if (tut.step == 0) {
					PrintfCenter(640, 240, "【ステップ1：イドウト ジャンプ】");
					PrintfCenter(640, 290, "Lスティック (A / Dキー) デ サユウニ イドウデキルゾ！");
					PrintfCenter(640, 325, "Aボタン (SPACE) デ ジャンプ、Bボタン (LSHIFT) デ ダッシュダ！");
				}
				else if (tut.step == 1) {
					PrintfCenter(640, 240, "【ステップ2：キンセツ コンボ】");
					PrintfCenter(640, 290, "Xボタン (ヒダリクリック) デ ケンヲ フル！");
					PrintfCenter(640, 325, "レンゾクデ オスト コンボニ ナルゾ！");
				}
				else if (tut.step == 2) {
					PrintfCenter(640, 235, "【ステップ3：ダッシュ カイヒ】");
					PrintfCenter(640, 280, "Bボタン (LSHIFT) ノ ダッシュチュウハ ムテキニ ナルゾ！");
					PrintfCenter(640, 315, "パリィ デキナイ コウゲキヤ レーザーハ");
					PrintfCenter(640, 350, "ダッシュデ スリヌケテ カイヒシヨウ！（2カイ）");
				}
				else if (tut.step == 3) {
					PrintfCenter(640, 235, "【ステップ4：パリィ（タマハネカエシ）】");
					PrintfCenter(640, 280, "フダンハ カタクテ ダメージガ アマリ トオラナイ！");
					PrintfCenter(640, 315, "タマガ アタル チョクゼンニ LB・RB (ミギクリック) デ パリィ！");
					PrintfCenter(640, 350, "ハネカエシテ ブレイクゲージヲ ケズロウ！");
				}
				else if (tut.step == 4) {
					PrintfCenter(640, 235, "【ステップ5：ブレイク チャンス！】");
					PrintfCenter(640, 280, "ゲージガ 0ニナルト テキガ ブレイク（キゼツ）スル！");
					PrintfCenter(640, 315, "ブレイクチュウハ ボウギョガ クズレテ ダイダメージ！");
					PrintfCenter(640, 350, "イッキニ コウゲキシテ タオシキロ！");
				}
				else if (tut.step == 5) {
					PrintfCenter(640, 240, "【チュートリアル クリア！】");
					PrintfCenter(640, 290, "キホンソウサハ バッチリダ！");
					PrintfCenter(640, 325, "ステージセレクトデ ボスニ イドモウ！");
				}

				if ((frame / 25) % 2 == 0) {
					PrintfCenter(640, 405, "PRESS A OR SPACE TO CONTINUE");
				}
			}
		}
		//ポーズ画面・操作説明の描画
		if (isPaused)
		{
			if (pauseMenuState == 2)
			{
				// 選択したデバイスの操作説明画像を表示
				int instTex = (instructionDevice == 0) ? operatingInstructionscontrollerTexture : operatingInstructionsTexture;
				Novice::DrawSprite(0, 0, instTex, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);
				PrintfCenter(640, 675, "PRESS A / SPACE / ESC TO BACK");
			}
			else if (pauseMenuState == 1)
			{
				// ポーズ2画像（コントローラー / キーボード / キャンセル）
				Novice::DrawSprite(0, 0, pause2Texture, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);

				// pause2.png の各文字位置に合わせた選択枠
				const int itemX[3] = { 275, 270, 275 };
				const int itemY[3] = { 25, 265, 480 };
				const int itemW[3] = { 800, 755, 625 };
				const int itemH[3] = { 185, 185, 185 };

				int selX = itemX[pause2Cursor];
				int selY = itemY[pause2Cursor];

				Novice::DrawBox(selX, selY, itemW[pause2Cursor], itemH[pause2Cursor], 0.0f, 0xFFDD00FF, kFillModeWireFrame);
				Novice::DrawBox(selX - 2, selY - 2, itemW[pause2Cursor] + 4, itemH[pause2Cursor] + 4, 0.0f, 0xFFDD00FF, kFillModeWireFrame);
				GetFont().Printf(selX - 45, selY + itemH[pause2Cursor] / 2 - 12, ">>");
			}
			else
			{
				// ポーズ画像
				Novice::DrawSprite(0, 0, pauseTexture, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);

				const int itemY[3] = { 85, 295, 495 };
				const int itemW[3] = { 660, 880, 1160 };
				const int itemH = 185;

				int selX = (kScreenW - itemW[pauseCursor]) / 2;
				int selY = itemY[pauseCursor];

				// 選択中の項目を黄色い枠と矢印で強調表示
				Novice::DrawBox(selX, selY, itemW[pauseCursor], itemH, 0.0f, 0xFFDD00FF, kFillModeWireFrame);
				Novice::DrawBox(selX - 2, selY - 2, itemW[pauseCursor] + 4, itemH + 4, 0.0f, 0xFFDD00FF, kFillModeWireFrame);
				GetFont().Printf(selX - 45, selY + itemH / 2 - 12, ">>");
			}
		}
		// タイトル画面の描画（td1_2_titlegamen.png + ステージ3浮遊粒子 + 左下スタート案内）
		if (scene == kTitle) {
			Novice::DrawSprite(
				0,
				0,
				titleScreenTexture,
				1.0f,
				1.0f,
				0.0f,
				0xFFFFFFFF
			);

			for (int i = 0; i < 18; i++) {
				float sx = static_cast<float>((i * 97 + frame * ((i % 2 == 0) ? 1 : -1) / 2) % kScreenW);
				if (sx < 0.0f) sx += kScreenW;
				float sy = static_cast<float>(60 + ((i * 61) % 520)) + sinf(frame * 0.04f + i * 0.9f) * 14.0f;
				float sr = 2.0f + static_cast<float>(i % 3) * 1.5f;
				unsigned int starCol = (i % 2 == 0) ? 0xBB77FF66 : 0x55EEFF66;
				Novice::DrawEllipse(static_cast<int>(sx), static_cast<int>(sy), static_cast<int>(sr), static_cast<int>(sr), 0.0f, starCol, kFillModeSolid);
			}

			if ((frame / 30) % 2 == 0)
			{
				const char* startText = "PRESS A OR SPACE TO START";
				int startX = 40;
				int startY = 650;
				GetFont().Draw(startX + 2, startY + 2, startText, 0x000000CC);
				GetFont().Printf(startX, startY, "%s", startText);
				GetFont().Printf(startX + 1, startY, "%s", startText);
			}
		}

		//ステージ選択画面の描画
		else if (scene == kStageSelect)
		{
			PrintfCenter(640, 35, "=== STAGE SELECT ===");
			const char* stageNames[kTotalStages] = { "STAGE 1", "STAGE 2", "STAGE 3" };
			const char* bossTypes[kTotalStages] = { "Jesse", "Crusher Type", "Wizard Type" };

			// 画面サイズ
			const int boxW = 380;
			const int boxH = 520;
			const int boxGap = 35;
			const int boxStartX = (kScreenW - (boxW * kTotalStages + boxGap * (kTotalStages - 1))) / 2;
			const int targetBoxY = 120; // 最終的なY座標

			const float scaleX = static_cast<float>(boxW) / 300.0f;
			const float scaleY = static_cast<float>(boxH) / 340.0f;

			for (int i = 0; i < kTotalStages; i++) {
				// 1枚ごとに6フレームずつ遅れて降りてくる計算（イージングアウト）
				int delay = i * 6;
				int animDuration = 28;
				int elapsed = stageSelectAnimTimer - delay;
				float t = static_cast<float>(elapsed) / static_cast<float>(animDuration);
				if (t < 0.0f) t = 0.0f;
				if (t > 1.0f) t = 1.0f;
				float easeOut = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);

				// 画面外上（-600）から targetBoxY（120）へ移動
				int boxY = static_cast<int>(-600.0f + (targetBoxY - (-600.0f)) * easeOut);

				bool isSelected = (i == selectedStage);
				unsigned int boxColor = isSelected ? 0x336699DD : 0x222233BB;
				int boxX = boxStartX + i * (boxW + boxGap);
				int centerX = boxX + boxW / 2;

				// 四角のベースを描画
				Novice::DrawBox(boxX, boxY, boxW, boxH, 0.0f, boxColor, kFillModeSolid);

				// 四角の中にキャラクター画像を透けさせて描画
				unsigned int shadowColor = isSelected ? 0xFFFFFF99 : 0xFFFFFF44;
				if (i == 0) {
					float spriteScale = 1.0f * (scaleX < scaleY ? scaleX : scaleY);
					int imgW = static_cast<int>(64 * spriteScale);
					int imgH = static_cast<int>(96 * spriteScale);
					int drawX = centerX - imgW / 2;
					int drawY = boxY + (boxH - imgH) / 2 + static_cast<int>(-30 * scaleY);

					Novice::DrawSprite(
						drawX - 20,
						drawY - 50,
						jesseshadowTexture,
						static_cast<float>(spriteScale * 1.5),
						static_cast<float>(spriteScale * 1.5),
						0.0f,
						shadowColor
					);
				}

				else if (i == 1) {
					float spriteScale = 1.0f * (scaleX < scaleY ? scaleX : scaleY);
					int imgW = static_cast<int>(64 * spriteScale);
					int imgH = static_cast<int>(96 * spriteScale);
					int drawX = centerX - imgW / 2;
					int drawY = boxY + (boxH - imgH) / 2 + static_cast<int>(-30 * scaleY);

					// ステージ2用のシルエット画像
					 Novice::DrawSprite(
						 drawX - 20,
						 drawY - 50,
						 stage2shadw,
						 static_cast<float>(spriteScale * 1.5),
						 static_cast<float>(spriteScale * 1.5),
						 0.0f,
						 shadowColor
					 );
				}
				else if (i == 2) {
					float spriteScale = 1.0f * (scaleX < scaleY ? scaleX : scaleY);
					int imgW = static_cast<int>(64 * spriteScale);
					int imgH = static_cast<int>(96 * spriteScale);
					int drawX = centerX - imgW / 2;
					int drawY = boxY + (boxH - imgH) / 2 + static_cast<int>(-30 * scaleY);

					// ステージ3用のシルエット画像
					Novice::DrawSprite(
						drawX - 30,
						drawY - 50,
						boss3ShadowTexture,
						static_cast<float>(spriteScale * 1.5),
						static_cast<float>(spriteScale * 1.5),
						0.0f,
						shadowColor
					);
				}
				// 枠線と文字を上から描画
				//ステージごとの枠線の色を変える
				if (i == 0)
				{
					Novice::DrawBox(boxX, boxY, boxW, boxH, 0.0f, RED, kFillModeWireFrame);
				}
				else if (i == 1)
				{
					Novice::DrawBox(boxX, boxY, boxW, boxH, 0.0f, GREEN, kFillModeWireFrame);
				}
				else if (i == 2)
				{
					Novice::DrawBox(boxX, boxY, boxW, boxH, 0.0f, BLUE, kFillModeWireFrame);
				}
				PrintfCenter(centerX, boxY + static_cast<int>(10 * scaleY), "%s", stageNames[i]);
				// ステージ番号とキャラ画像の間の位置に調整
				PrintfCenter(centerX, boxY + static_cast<int>(35 * scaleY), "%s", bossTypes[i]);
				// ステージキャラの特徴
				PrintfCenter(centerX, boxY + static_cast<int>(200 * scaleY), "トクチョウ");
				// ステージ1のトクチョウ
				if (i == 0)
				{
					PrintfCenter(centerX, boxY + static_cast<int>(230 * scaleY), "エンキョリコウゲキガトクイ");
					PrintfCenter(centerX, boxY + static_cast<int>(255 * scaleY), "コウゲキウケスギルトオコル");
				}
				// ステージ2のトクチョウ
				else if (i == 1)
				{
					PrintfCenter(centerX, boxY + static_cast<int>(230 * scaleY), "トッシンヤショウゲキハデコウゲキ");
					PrintfCenter(centerX, boxY + static_cast<int>(255 * scaleY), "ガメンヲハンテンサセテクる");
				}
				// ステージ3のトクチョウ
				else if (i == 2)
				{
					PrintfCenter(centerX, boxY + static_cast<int>(230 * scaleY), "ワープヤレーザーヲツカウ");
					PrintfCenter(centerX, boxY + static_cast<int>(255 * scaleY), "ピンチニナルトジカンヲトメル");
				}
			}
			// 画面下部に戻る案内を表示
			PrintfCenter(640, 670, "Lスティック / A・D : センタク    A / SPACE : ケッテイ    B / ESC : タイトルニモドル");
		}
		else if (scene == kGameOver) {
			Novice::DrawBox(400, 240, 480, 200, 0.0f, 0x000000CC, kFillModeSolid);
			PrintfCenter(640, 270, "YOU DIED");
			PrintfCenter(640, 390, "PRESS A OR SPACE TO RETURN TO SELECT");
		}
		// ゲームクリア画面の描画
		else if (scene == kVictory) {
			Novice::DrawBox(360, 180, 560, 340, 0.0f, 0x000000DD, kFillModeSolid);
			Novice::DrawBox(360, 180, 560, 340, 0.0f, 0xFFDD44FF, kFillModeWireFrame);

			const char* bossNames[3] = { "Jesse", "CRUSHER BOSS", "WIZARD BOSS" };
			PrintfCenter(640, 215, "=== STAGE %d CLEAR! ===", currentStage + 1);
			PrintfCenter(640, 260, "DEFEATED : %s", bossNames[currentStage]);

			PrintfCenter(640, 325, "CLEAR TIME : %.2f SEC", playFrames / 60.0f);
			PrintfCenter(640, 365, "BEST TIME  : %.2f SEC", bestFrames[currentStage] / 60.0f);

			if ((frame / 25) % 2 == 0) {
				PrintfCenter(640, 445, "PRESS SPACE TO RETURN TO SELECT");
			}
		}

		// 暗幕の描画を
		if (fadeAlpha > 0) {
			Novice::DrawBox(0, 0, kScreenW, kScreenH, 0.0f, 0x00000000 | static_cast<unsigned int>(fadeAlpha), kFillModeSolid);
		}

		Novice::EndFrame();

		// タイトル画面でESCを押したとき終了する
		if (scene == kTitle && preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) {
			break;
		}
	}

	Novice::Finalize();
	return 0;
}