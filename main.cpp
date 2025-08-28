#include <Novice.h>
#include <stdint.h>
#include <chrono>
#include <string>
#include <sstream>
#include <vector>
#include <algorithm>
#include <curl/curl.h>
#include <future>
#include <json.hpp>
#include <cstdlib>
#include <ctime>
#include <random>

const char kWindowTitle[] = "LE4A_18_ヒワタシ_ミチヤ";
using json = nlohmann::json;

struct UserData {
	std::string name;
	std::string password;
	std::string token;
	int id;
};

void SetRandom() {

	srand(unsigned int(time(nullptr)));

}

float RandomFloat(float min, float max) {

	//ランダムエンジン
	static std::random_device seed;
	static std::default_random_engine engine(seed());

	//最小値と最大値が逆の場合、入れ替える
	if (min > max) {
		std::swap(min, max);
	}

	std::uniform_real_distribution<float> dist(min, max);

	float result = dist(engine);

	return result;

}

std::wstring ConvertString(const std::string& str) {
	int len = MultiByteToWideChar(
		CP_UTF8, 0, str.data(), (int)str.size(), NULL, 0);
	std::wstring wstr(len, 0);
	MultiByteToWideChar(
		CP_UTF8, 0, str.data(), (int)str.size(), &wstr[0], len);
	return wstr;
}

void WriteUtf8(const std::string& str) {
	std::wstring wstr = ConvertString(str);
	DWORD dword;
	WriteConsoleW(GetStdHandle(
		STD_OUTPUT_HANDLE), wstr.c_str(),
		(DWORD)wstr.size(), &dword, nullptr);

}

//レスポンスを格納するためのコールバック関数
static size_t WriteCallback(void* contents, size_t size, size_t nmenb, void* userp) {
	((std::string*)userp)->append((char*)contents, size * nmenb);
	return size * nmenb;
}

std::future<std::string> PostScoreAsync(int score, UserData& userdata);
std::future<std::string> Login(UserData& userdata);
std::future<std::string> GetAllScoresAsync(UserData& userdata);

struct Vector2 {
	float x;
	float y;
};

struct Circle
{
	Vector2 point;
	float radius;
};

struct Target {
	Circle circle{};
};

//円の内側かどうかを求める
bool IsInside(Vector2 point, Circle circle) {

	float lengthX = point.x - circle.point.x;
	float lengthY = point.y - circle.point.y;

	if (std::sqrtf(lengthX * lengthX + lengthY * lengthY) < circle.radius) {
		return true;
	}

	return false;

}

//ターゲットをクリックしたかどうか
bool IsClickOnTarget(const Vector2& mousePoint, Target& target) {

	if (Novice::IsTriggerMouse(0)) {

		if (IsInside(mousePoint, target.circle)) {
			return true;
		}

	}

	return false;

}

//ターゲットを次の座標に移動
void SetTarget(Target& target) {

	target.circle.point.x = RandomFloat(10.0f + target.circle.radius, 1270.0f - target.circle.radius);
	target.circle.point.y = RandomFloat(10.0f + target.circle.radius, 710.0f - target.circle.radius);

}

// Windowsアプリでのエントリーポイント(main関数)
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {

	// ライブラリの初期化
	Novice::Initialize(kWindowTitle, 1280, 720);

	//ランダムセット
	SetRandom();

	// キー入力結果を受け取る箱
	char keys[256] = {0};
	char preKeys[256] = {0};
	//ゲームのスコア
	int32_t score = 0;
	//加算点数
	int32_t addScore = 100;
	//経過時間
	float currentTime = 0.0f;
	//ゲームの時間
	float gameTime = 20.0f;
	//マウス座標
	Vector2 mousePoint{};
	//的
	Target target{};
	target.circle.point.x = 640.0f;
	target.circle.point.y = 360.0f;
	target.circle.radius = 50.0f;

	UserData userdata;
	userdata.name = "guest";
	userdata.password = "password";

	enum Scene {
		WAIT_START,
		RUNNING,
		RESULT,
		RANKING,
		kMax,
	};

	Scene scene = WAIT_START;

	std::string rankingText;

	auto lastTime = std::chrono::steady_clock::now();
	//起動時にログイン
	Login(userdata);

	// ウィンドウの×ボタンが押されるまでループ
	while (Novice::ProcessMessage() == 0) {
		// フレームの開始
		Novice::BeginFrame();

		// キー入力を受け取る
		memcpy(preKeys, keys, 256);
		Novice::GetHitKeyStateAll(keys);

		///
		/// ↓更新処理ここから
		///

		int mousePointX = 0;
		int mousePointY = 0;

		Novice::GetMousePosition(&mousePointX, &mousePointY);

		mousePoint = { float(mousePointX), float(mousePointY) };

		switch (scene)
		{
		case WAIT_START: {

			if (IsClickOnTarget(mousePoint, target)) {
				currentTime = gameTime;
				lastTime = std::chrono::steady_clock::now();
				scene = RUNNING;
				score += addScore;
				SetTarget(target);
			}

			break;
		}
		case RUNNING: {

			auto now = std::chrono::steady_clock::now();

			std::chrono::duration<float> deltaTime = now - lastTime;

			currentTime -= deltaTime.count();

			lastTime = now;

			if (currentTime < 0.0f) {
				scene = RESULT;
			}

			if (IsClickOnTarget(mousePoint, target)) {
				score += addScore;
				SetTarget(target);
			}

			break;
		}
		case RESULT: {

			if (keys[DIK_RETURN] and not preKeys[DIK_RETURN]) {

				std::string postRes = PostScoreAsync(score, userdata).get();
				std::string allScoresJson = GetAllScoresAsync(userdata).get();

				try {

					nlohmann::json j = nlohmann::json::parse(allScoresJson);
					rankingText = "Ranking Top 5:\n";
					int i = 0;
					for (const auto& entry : j) {
						int rankScore = entry["score"];
						rankingText += std::to_string(i + 1) + ". " +
							std::to_string(rankScore) + "\n";
						++i;
					}

				}
				catch (...) {
					rankingText = "[Ranking Error]";
				}

				scene = RANKING;
			}

			break;
		}
		case RANKING: {

			if (keys[DIK_RETURN] and not preKeys[DIK_RETURN]) {
				scene = WAIT_START;
				score = 0;
				target.circle.point.x = 640.0f;
				target.circle.point.y = 360.0f;
				//トークンが有効化されるように再度ログイン
				Login(userdata);

			}

			break;
		}

		default:
			break;
		}

		///
		/// ↑更新処理ここまで
		///

		///
		/// ↓描画処理ここから
		///

		switch (scene)
		{
		case WAIT_START: {

			Novice::ScreenPrintf(560, 460, "Click on the circle");
			Novice::DrawEllipse(int(target.circle.point.x), int(target.circle.point.y), int(target.circle.radius), int(target.circle.radius), 0.0f, RED, kFillModeSolid);

			break;
		}
		case RUNNING: {

			Novice::ScreenPrintf(10, 60, "Score: %d", score);
			Novice::ScreenPrintf(10, 100, "Time: %1.2f", currentTime);
			Novice::DrawEllipse(int(target.circle.point.x), int(target.circle.point.y), int(target.circle.radius), int(target.circle.radius), 0.0f, RED, kFillModeSolid);

			break;
		}
		case RESULT: {

			Novice::ScreenPrintf(560, 240, "Score: %d", score);

			Novice::ScreenPrintf(560, 360, "Press ENTER to submit score");

			break;
		}
		case RANKING: {

			std::istringstream iss(rankingText);
			std::string line;
			int y = 200;

			while (std::getline(iss, line))
			{
				Novice::ScreenPrintf(480, y, "%s", line.c_str());
				y += 20;
			}

			Novice::ScreenPrintf(480, 360, "Press ENTER to play again");

			break;
		}
			
		default:
			break;
		}

		Novice::ScreenPrintf(10, 10, "LE4A_18");

		///
		/// ↑描画処理ここまで
		///

		// フレームの終了
		Novice::EndFrame();

		// ESCキーが押されたらループを抜ける
		if (preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) {
			break;
		}
	}

	// ライブラリの終了
	Novice::Finalize();
	return 0;
}

std::future<std::string> PostScoreAsync(int score, UserData& userdata) {

	return std::async(std::launch::async, [score, userdata]() -> std::string {

		CURL* curl = curl_easy_init();

		if (not curl) {
			return "CURL初期化エラー";
		}

#pragma warning(push)
#pragma warning(disable : 26495) //Visual Studioの未初期化警告の抑制
		json body = json::object();
		body["score"] = score;
#pragma warning(pop)

		std::string token = userdata.token;
		std::string bodyStr = body.dump();
		std::string authHeader = "Authorization: Bearer " + token;

		struct curl_slist* headers = nullptr;
		headers = curl_slist_append(headers, "Content-Type:application/json");
		headers = curl_slist_append(headers, authHeader.c_str());

		std::string response;
		curl_easy_setopt(curl, CURLOPT_URL, "https://swgame-ochre.vercel.app/scores");
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
		curl_easy_setopt(curl, CURLOPT_POST, 1L);
		curl_easy_setopt(curl, CURLOPT_POSTFIELDS, bodyStr.c_str());
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

		CURLcode res = curl_easy_perform(curl);

		//HTTPステータスコードを取得
		long httpCode = 0;
		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);

		curl_slist_free_all(headers);
		curl_easy_cleanup(curl);

		if (res != CURLE_OK) {
			return std::string("通信エラー: ") + curl_easy_strerror(res);
		}

		//ステータスコード付きでレスポンスを返す
		std::stringstream ss;
		ss << "HTTP " << httpCode << ": " << response;
		return ss.str();

		});

}

std::future<std::string> Login(UserData& userdata)
{
	return std::async(std::launch::async, [&userdata]()->std::string {

		CURL* curl = curl_easy_init();

		if (not curl) {
			return "CURL初期化エラー";
		}

#pragma warning(push)
#pragma warning(disable : 26495) //Visual Studioの未初期化警告の抑制
		json body = json::object();
		body["name"] = userdata.name;
		body["password"] = userdata.password;
#pragma warning(pop)

		std::string bodyStr = body.dump();

		struct curl_slist* headers = nullptr;
		headers = curl_slist_append(headers, "Content-Type:application/json");

		std::string response;
		curl_easy_setopt(curl, CURLOPT_URL, "https://swgame-ochre.vercel.app/users/login");
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
		curl_easy_setopt(curl, CURLOPT_POST, 1L);
		curl_easy_setopt(curl, CURLOPT_POSTFIELDS, bodyStr.c_str());
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

		CURLcode res = curl_easy_perform(curl);

		//HTTPステータスコードを取得
		long httpCode = 0;
		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);

		curl_slist_free_all(headers);
		curl_easy_cleanup(curl);

		if (res != CURLE_OK) {
			return std::string("通信エラー: ") + curl_easy_strerror(res);
		}

		json jRes = json::parse(response);

		std::string token = jRes["token"];

		userdata.token = token;

		//ステータスコード付きでレスポンスを返す
		std::stringstream ss;
		ss << "HTTP " << httpCode << ": " << response;
		return ss.str();

		});
}

std::future<std::string> GetAllScoresAsync(UserData& userdata) {

	return std::async(std::launch::async, [userdata]() -> std::string {

		CURL* curl = curl_easy_init();

		if (not curl) {
			return "CRUL初期化エラー";
		}

		std::string token = userdata.token;
		std::string authHeader = "Authorization: Bearer " + token;

		struct curl_slist* headers = nullptr;
		headers = curl_slist_append(headers, "Content-Type:application/json");
		headers = curl_slist_append(headers, authHeader.c_str());

		std::string response;
		curl_easy_setopt(curl, CURLOPT_URL, "https://swgame-ochre.vercel.app/scores");
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
		curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

		CURLcode res = curl_easy_perform(curl);
		curl_easy_cleanup(curl);

		if (res != CURLE_OK) {
			return std::string("取得エラー: ") + curl_easy_strerror(res);
		}

		return response;

		});

}
