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

const char kWindowTitle[] = "LE4A_18_ヒワタシ_ミチヤ";
using json = nlohmann::json;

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

std::future<std::string> PostScoreAsync(int score);
std::future<std::string> GetAllScoresAsync();

// Windowsアプリでのエントリーポイント(main関数)
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {

	// ライブラリの初期化
	Novice::Initialize(kWindowTitle, 1280, 720);

	// キー入力結果を受け取る箱
	char keys[256] = {0};
	char preKeys[256] = {0};
	//ゲームのスコア
	int32_t score = 0;
	//経過時間
	float currentTime = 0.0f;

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

		switch (scene)
		{
		case WAIT_START: {

			if (keys[DIK_SPACE] and not preKeys[DIK_SPACE]) {
				currentTime = 0.0f;
				lastTime = std::chrono::steady_clock::now();
				scene = RUNNING;
			}

			break;
		}
		case RUNNING: {

			auto now = std::chrono::steady_clock::now();

			std::chrono::duration<float> deltaTime = now - lastTime;

			currentTime += deltaTime.count();

			lastTime = now;

			if (keys[DIK_SPACE] and not preKeys[DIK_SPACE]) {
				
				if (currentTime > 10.001f) {
					score = 0;
				}
				else {
					score = int(currentTime * 100.0f);
				}
				
				scene = RESULT;
			}

			break;
		}
		case RESULT: {

			if (keys[DIK_RETURN] and not preKeys[DIK_RETURN]) {

				std::string postRes = PostScoreAsync(score).get();
				std::string allScoresJson = GetAllScoresAsync().get();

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

			if (keys[DIK_SPACE] and not preKeys[DIK_SPACE]) {
				scene = WAIT_START;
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

			Novice::ScreenPrintf(560, 360, "Press SPACE to start");

			break;
		}
		case RUNNING: {

			if (currentTime < 7.0f) {
				Novice::ScreenPrintf(560, 360, "%1.2f", currentTime);
			}

			break;
		}
		case RESULT: {

			Novice::ScreenPrintf(560, 240, "Your Time: %1.4fs Score: %d", currentTime, score);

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

			Novice::ScreenPrintf(480, 360, "Press SPACE to play again");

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

std::future<std::string> PostScoreAsync(int score) {

	return std::async(std::launch::async, [score]() -> std::string {

		CURL* curl = curl_easy_init();

		if (not curl) {
			return "CURL初期化エラー";
		}

#pragma warning(push)
#pragma warning(disable : 26495) //Visual Studioの未初期化警告の抑制
		json body = json::object();
		body["score"] = score;
#pragma warning(pop)

		std::string bodyStr = body.dump();

		struct curl_slist* headers = nullptr;
		headers = curl_slist_append(headers, "Content-Type:application/json");

		std::string response;
		curl_easy_setopt(curl, CURLOPT_URL, "https://swgame-ochre.vercel.app");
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

std::future<std::string> GetAllScoresAsync() {

	return std::async(std::launch::async, []() -> std::string {

		CURL* curl = curl_easy_init();

		if (not curl) {
			return "CRUL初期化エラー";
		}

		std::string response;
		curl_easy_setopt(curl, CURLOPT_URL, "https://swgame-ochre.vercel.app");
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
