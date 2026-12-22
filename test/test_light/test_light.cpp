#include <unity.h>
#include <string>
#include <ArduinoJson.h>
#include "../../HomeAssistantProtocol.h"
#include "../../Slug.h"

static LightState light;
static uint32_t transition_ms;

void setUp() { light = LightState(); transition_ms = 400; }
void tearDown() {}

static bool command(const std::string& message)
{
  return apply_command(message.c_str(), message.size(), light, transition_ms);
}

void test_power_up_light()
{
  TEST_ASSERT_TRUE(light.on);
  TEST_ASSERT_EQUAL(255, light.r);
  TEST_ASSERT_EQUAL(218, light.g);
  TEST_ASSERT_EQUAL(107, light.b);
  TEST_ASSERT_EQUAL(255, light.brightness);
}

void test_full_command()
{
  TEST_ASSERT_TRUE(command(R"({"state":"ON","brightness":40,"color":{"r":1,"g":2,"b":3},"transition":2.5})"));
  TEST_ASSERT_TRUE(light.on);
  TEST_ASSERT_EQUAL(40, light.brightness);
  TEST_ASSERT_EQUAL(1, light.r);
  TEST_ASSERT_EQUAL(2, light.g);
  TEST_ASSERT_EQUAL(3, light.b);
  TEST_ASSERT_EQUAL(2500, transition_ms);
}

void test_missing_fields_keep_their_value()
{
  LightState expected;
  expected.on = false;
  TEST_ASSERT_TRUE(command(R"({"state":"OFF"})"));
  TEST_ASSERT_TRUE(light == expected);

  expected.on = true;
  TEST_ASSERT_TRUE(command(R"({"state":"ON"})"));
  TEST_ASSERT_TRUE(light == expected);

  expected.brightness = 7;
  TEST_ASSERT_TRUE(command(R"({"brightness":7})"));
  TEST_ASSERT_TRUE(light == expected);
  TEST_ASSERT_EQUAL(400, transition_ms);
}

void test_brightness_zero_is_off_and_remembers()
{
  TEST_ASSERT_TRUE(command(R"({"state":"ON","brightness":0})"));
  TEST_ASSERT_FALSE(light.on);
  TEST_ASSERT_EQUAL(255, light.brightness);
}

void test_invalid_commands_change_nothing()
{
  const char* invalid[] = {
    "", "ON", "[]", "{", R"({"state":"on"})", R"({"state":1})", R"({"state":"OFF","brightness":256})",
    R"({"state":"OFF","brightness":-1})", R"({"state":"OFF","brightness":"9"})", R"({"state":"OFF","color":5})",
    R"({"state":"OFF","color":{"r":10,"g":300,"b":0}})", R"({"state":"OFF","transition":-1})",
    R"({"state":"OFF","transition":"slow"})"};
  for(const char* message : invalid)
  {
    TEST_ASSERT_FALSE_MESSAGE(command(message), message);
    TEST_ASSERT_TRUE_MESSAGE(light == LightState(), message);
    TEST_ASSERT_EQUAL_MESSAGE(400, transition_ms, message);
  }
}

void test_long_transition_is_limited()
{
  TEST_ASSERT_TRUE(command(R"({"state":"ON","transition":1e9})"));
  TEST_ASSERT_EQUAL(300000, transition_ms);
}

void test_state_can_be_read_back()
{
  command(R"({"state":"OFF","brightness":33,"color":{"r":9,"g":8,"b":7}})");
  LightState sent = light;
  std::string message = state_message(light);
  TEST_ASSERT_EQUAL_STRING(R"({"state":"OFF","brightness":33,"color_mode":"rgb","color":{"r":9,"g":8,"b":7}})", message.c_str());
  light = LightState();
  TEST_ASSERT_TRUE(command(message));
  TEST_ASSERT_TRUE(light == sent);
}

void test_discovery()
{
  LampIdentity lamp = {"a1b2c3d4e5f6", "Lámpara 1", "Salón", "lampara-1", "v1"};
  std::string message = discovery_message(lamp);
  DynamicJsonDocument json(4096);
  TEST_ASSERT_FALSE(deserializeJson(json, message));
  TEST_ASSERT_FALSE(json.overflowed());
  TEST_ASSERT_EQUAL_STRING("json", json["schema"]);
  TEST_ASSERT_EQUAL_STRING("lamp/a1b2c3d4e5f6/set", json["command_topic"]);
  TEST_ASSERT_EQUAL_STRING("light.lampara_1", json["default_entity_id"]);
  TEST_ASSERT_EQUAL_STRING("rgb", json["supported_color_modes"][0]);
  TEST_ASSERT_EQUAL_STRING("lamp_a1b2c3d4e5f6", json["device"]["identifiers"][0]);
  TEST_ASSERT_EQUAL_STRING("Salón", json["device"]["suggested_area"]);
  TEST_ASSERT_EQUAL_STRING("v1", json["origin"]["sw_version"]);

  /* The longest one fits in the buffer of the MQTT client (1536), with its topic and header */
  lamp.name = lamp.area = lamp.host_name = std::string(32, 'x');
  lamp.version = std::string(50, 'v');
  TEST_ASSERT_LESS_THAN(1400, discovery_message(lamp).size());
}

void test_slug()
{
  TEST_ASSERT_EQUAL_STRING("cocina-1", make_slug("Cocina 1", '-').c_str());
  TEST_ASSERT_EQUAL_STRING("nino_unico_a", make_slug("  Niño ÚNICO: á! ", '_').c_str());
  TEST_ASSERT_EQUAL_STRING("lamp", make_slug("???", '-').c_str());
}

void test_brightness_curve()
{
  TEST_ASSERT_EQUAL(0, brightness_to_output(0));
  TEST_ASSERT_EQUAL(255, brightness_to_output(255));
  TEST_ASSERT_EQUAL_MESSAGE(3, brightness_to_output(1), "The lowest brightness must be visible");
  TEST_ASSERT_EQUAL(56, brightness_to_output(128));
  for(int i = 1; i < 256; i++)
  {
    TEST_ASSERT_GREATER_OR_EQUAL_MESSAGE(brightness_to_output(i - 1), brightness_to_output(i), "More must never be darker");
  }
}

int main()
{
  UNITY_BEGIN();
  RUN_TEST(test_power_up_light);
  RUN_TEST(test_full_command);
  RUN_TEST(test_missing_fields_keep_their_value);
  RUN_TEST(test_brightness_zero_is_off_and_remembers);
  RUN_TEST(test_invalid_commands_change_nothing);
  RUN_TEST(test_long_transition_is_limited);
  RUN_TEST(test_state_can_be_read_back);
  RUN_TEST(test_discovery);
  RUN_TEST(test_slug);
  RUN_TEST(test_brightness_curve);
  return UNITY_END();
}
