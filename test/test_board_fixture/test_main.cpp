#include <unity.h>

#include <ArduinoJson.h>

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "BoardProfile.h"
#include "Config.h"

using namespace SQM;

// Each board's default config, with every feature off and then on, and the
// board's pin lists, shared with the web UI (test/fixtures/board-defaults.json).
// The device accepts each config here; web/src/__tests__/boardDefaults.test.ts
// checks that the settings page accepts them too, so a board's fresh config
// always saves. SQM_WRITE_FIXTURES=1 rewrites the fixture after a change.

namespace
{
    const char *FIXTURE = "test/fixtures/board-defaults.json";
    const Board BOARDS[] = {Board::Esp32Dev, Board::Esp32S3Eth, Board::Esp32S3Zero};

    std::string readFile(const char *path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    Config everythingOn(Board board)
    {
        Config cfg = Config::createDefault(board);
        cfg.gps.enabled = true;
        cfg.rain.enabled = true;
        cfg.wind.enabled = true;
        cfg.wind.directionEnabled = true;
        cfg.sky.sqmlEnabled = cfg.sensor.i2c2Configured(); // the classic board has no second bus
        return cfg;
    }

    void addConfig(JsonObject entry, const char *key, Board board, const Config &cfg)
    {
        std::string error;
        TEST_ASSERT_TRUE_MESSAGE(cfg.validate(boardProfile(board), &error), error.c_str());
        DynamicJsonDocument parsed(32768);
        TEST_ASSERT_FALSE(deserializeJson(parsed, cfg.toJson()));
        entry[key] = parsed.as<JsonObjectConst>();
    }

    void addPins(JsonObject entry, Board board)
    {
        // As /api/status sends them (board.gpios, board.wakeGpios).
        entry["gpios"] = pinRanges(boardProfile(board).validGpios);
        entry["wakeGpios"] = pinRanges(boardProfile(board).rtcGpios);
    }

    std::string expectedFixture()
    {
        DynamicJsonDocument doc(262144);
        doc["about"] = "Each board's default config (all features off, then on) and its pin lists, written by "
                       "test/test_board_fixture (SQM_WRITE_FIXTURES=1) and checked by the web UI in "
                       "web/src/__tests__/boardDefaults.test.ts, so a board's fresh config always passes the settings page.";
        JsonArray boards = doc.createNestedArray("boards");
        for (Board board : BOARDS)
        {
            JsonObject entry = boards.createNestedObject();
            entry["id"] = boardId(board);
            addPins(entry, board);
            addConfig(entry, "defaults", board, Config::createDefault(board));
            addConfig(entry, "everythingOn", board, everythingOn(board));
        }
        std::string text;
        serializeJsonPretty(doc, text);
        return text + "\n";
    }
} // namespace

void setUp() {}
void tearDown() {}

void test_fixture_matches_the_firmware()
{
    const std::string expected = expectedFixture();
    const char *write = std::getenv("SQM_WRITE_FIXTURES");
    if (write && std::string(write) == "1")
        std::ofstream(FIXTURE) << expected;
    TEST_ASSERT_TRUE_MESSAGE(
        readFile(FIXTURE) == expected, "test/fixtures/board-defaults.json is stale: rerun with SQM_WRITE_FIXTURES=1 and commit it");
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_fixture_matches_the_firmware);
    return UNITY_END();
}
