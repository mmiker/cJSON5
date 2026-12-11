/*
  Copyright (c) 2009-2017 Dave Gamble and cJSON contributors

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
  THE SOFTWARE.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unity/examples/unity_config.h"
#include "unity/src/unity.h"
#include "common.h"

#if CJSON_JSONC

static void assert_parse_jsonc(const char *json)
{
    cJSON *item = cJSON_ParseJSONC(json);
    TEST_ASSERT_NOT_NULL_MESSAGE(item, json);
    cJSON_Delete(item);
}

static void assert_not_parse_jsonc(const char *json)
{
    cJSON *item = cJSON_ParseJSONC(json);
    TEST_ASSERT_NULL_MESSAGE(item, json);
}

static cJSON *get_item(cJSON *object, const char *name)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    TEST_ASSERT_NOT_NULL_MESSAGE(item, name);
    return item;
}

static void parse_jsonc_should_parse_comments(void)
{
    cJSON *item = NULL;

    assert_parse_jsonc("// leading comment\n{}");
    assert_parse_jsonc("{/* block */}");
    assert_parse_jsonc("/* before */ { /* between */ } /* after */");
    assert_parse_jsonc("{\"a\": 1 // line comment\n}");
    assert_parse_jsonc("{\"a\": /* value */ 1, /* next */ \"b\": 2}");
    assert_parse_jsonc("{/* * ** *** **** */}");

    item = cJSON_ParseJSONC("{\n  // a comment\n  \"a\": 1\n}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "a")->valueint);
    cJSON_Delete(item);

    /* comment markers inside strings are not comments */
    item = cJSON_ParseJSONC("{\"a\": \"/* not a comment */ // nor this\"}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_STRING("/* not a comment */ // nor this", get_item(item, "a")->valuestring);
    cJSON_Delete(item);
}

static void parse_jsonc_should_parse_trailing_commas(void)
{
    cJSON *item = NULL;

    assert_parse_jsonc("[1, 2, 3,]");
    assert_parse_jsonc("{\"a\": 1, \"b\": 2,}");
    assert_parse_jsonc("{\"a\": [1,],}");
    assert_parse_jsonc("[\n  1,\n  2,\n]");
    assert_parse_jsonc("{\n  \"a\": 1,\n}");

    item = cJSON_ParseJSONC("[1, 2,]");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(2, cJSON_GetArraySize(item));
    TEST_ASSERT_EQUAL_INT(2, cJSON_GetArrayItem(item, 1)->valueint);
    cJSON_Delete(item);
}

static void parse_jsonc_should_accept_plain_json(void)
{
    assert_parse_jsonc("null");
    assert_parse_jsonc("[true, false, null, 1, -2.5, 1e3, \"text\"]");
    assert_parse_jsonc("{\"a\": {\"b\": [1, 2, 3]}}");
    assert_parse_jsonc("\xEF\xBB\xBF{\"a\": 1}");
}

static void parse_jsonc_should_reject_json5_extensions(void)
{
    /* unquoted keys */
    assert_not_parse_jsonc("{a: 1}");
    assert_not_parse_jsonc("{null: 1}");
    assert_not_parse_jsonc("{1: 2}");

    /* single quoted strings */
    assert_not_parse_jsonc("'text'");
    assert_not_parse_jsonc("{'a': 1}");

    /* extended numbers */
    assert_not_parse_jsonc("[0x10]");
    assert_not_parse_jsonc("[+1]");
    assert_not_parse_jsonc("[.5]");
    assert_not_parse_jsonc("Infinity");
    assert_not_parse_jsonc("[-Infinity]");
    assert_not_parse_jsonc("NaN");

    /* extended string escapes */
    assert_not_parse_jsonc("\"\\x41\"");
    assert_not_parse_jsonc("\"\\v\"");
    assert_not_parse_jsonc("\"\\0\"");
    assert_not_parse_jsonc("\"\\a\"");
    assert_not_parse_jsonc("\"a\\\nb\"");
}

static void parse_jsonc_should_reject_invalid_input(void)
{
    assert_not_parse_jsonc("/* unterminated");
    assert_not_parse_jsonc("{\"a\": 1 /* unterminated");
    assert_not_parse_jsonc("[1 // no closing bracket");
    assert_not_parse_jsonc("[1,,]");
    assert_not_parse_jsonc("{\"a\": 1,,}");
    assert_not_parse_jsonc("[,]");
    assert_not_parse_jsonc("{,}");
    assert_not_parse_jsonc("{\"a\": 1");
}

static void parse_jsonc_should_require_null_termination(void)
{
    const char *end = NULL;
    cJSON *item = NULL;

    item = cJSON_ParseJSONCWithOpts("{\"a\": 1} // trailing comment\n", &end, 1);
    TEST_ASSERT_NOT_NULL(item);
    cJSON_Delete(item);

    item = cJSON_ParseJSONCWithOpts("null /* comment */", &end, 1);
    TEST_ASSERT_NOT_NULL(item);
    cJSON_Delete(item);

    /* a line comment may end at the end of the input without a newline */
    item = cJSON_ParseJSONCWithOpts("{\"a\": 1} // no newline", &end, 1);
    TEST_ASSERT_NOT_NULL(item);
    cJSON_Delete(item);

    item = cJSON_ParseJSONCWithOpts("{\"a\": 1} garbage", &end, 1);
    TEST_ASSERT_NULL(item);

    item = cJSON_ParseJSONCWithOpts("{\"a\": 1} garbage", &end, 0);
    TEST_ASSERT_NOT_NULL(item);
    cJSON_Delete(item);
}

static void json_parser_should_stay_strict(void)
{
    TEST_ASSERT_NULL(cJSON_Parse("// comment\n{}"));
    TEST_ASSERT_NULL(cJSON_Parse("{/* block */}"));
    TEST_ASSERT_NULL(cJSON_Parse("[1,]"));
    TEST_ASSERT_NULL(cJSON_Parse("{\"a\": 1,}"));
}

static void parse_jsonc_should_produce_normal_json_output(void)
{
    cJSON *item = cJSON_ParseJSONC("{\"a\": 1, /* comment */ \"b\": [\"x\",],}");
    char *printed = NULL;

    TEST_ASSERT_NOT_NULL(item);
    printed = cJSON_PrintUnformatted(item);
    TEST_ASSERT_NOT_NULL(printed);
    TEST_ASSERT_EQUAL_STRING("{\"a\":1,\"b\":[\"x\"]}", printed);

    free(printed);
    cJSON_Delete(item);
}

#endif /* CJSON_JSONC */

int CJSON_CDECL main(void)
{
    UNITY_BEGIN();
#if CJSON_JSONC
    RUN_TEST(parse_jsonc_should_parse_comments);
    RUN_TEST(parse_jsonc_should_parse_trailing_commas);
    RUN_TEST(parse_jsonc_should_accept_plain_json);
    RUN_TEST(parse_jsonc_should_reject_json5_extensions);
    RUN_TEST(parse_jsonc_should_reject_invalid_input);
    RUN_TEST(parse_jsonc_should_require_null_termination);
    RUN_TEST(json_parser_should_stay_strict);
    RUN_TEST(parse_jsonc_should_produce_normal_json_output);
#endif
    return UNITY_END();
}
