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
#include <math.h>

#include "unity/examples/unity_config.h"
#include "unity/src/unity.h"
#include "common.h"

#if CJSON_JSON5

static void assert_parse_json5(const char *json)
{
    cJSON *item = cJSON_ParseJSON5(json);
    TEST_ASSERT_NOT_NULL_MESSAGE(item, json);
    cJSON_Delete(item);
}

static void assert_not_parse_json5(const char *json)
{
    cJSON *item = cJSON_ParseJSON5(json);
    TEST_ASSERT_NULL_MESSAGE(item, json);
}

static cJSON *get_item(cJSON *object, const char *name)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    TEST_ASSERT_NOT_NULL_MESSAGE(item, name);
    return item;
}

static void parse_json5_should_parse_comments(void)
{
    cJSON *item = NULL;

    assert_parse_json5("// leading comment\n{}");
    assert_parse_json5("{/* block */}");
    assert_parse_json5("/* before */ { /* between */ } /* after */");
    assert_parse_json5("{a: 1 // line comment\n}");
    assert_parse_json5("{a: /* value */ 1, /* next */ b: 2}");

    item = cJSON_ParseJSON5("{a: 1 // trailing comment\n}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "a")->valueint);
    cJSON_Delete(item);
}

static void parse_json5_should_parse_unquoted_keys(void)
{
    cJSON *item = NULL;

    item = cJSON_ParseJSON5("{a: 1, $b: 2, _c: 3, d4: 4}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "a")->valueint);
    TEST_ASSERT_EQUAL_INT(2, get_item(item, "$b")->valueint);
    TEST_ASSERT_EQUAL_INT(3, get_item(item, "_c")->valueint);
    TEST_ASSERT_EQUAL_INT(4, get_item(item, "d4")->valueint);
    cJSON_Delete(item);

    /* unicode escape in an identifier */
    item = cJSON_ParseJSON5("{\\u0061: 1}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "a")->valueint);
    cJSON_Delete(item);

    /* characters after an escape continue the identifier */
    item = cJSON_ParseJSON5("{\\u00611: 1}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "a1")->valueint);
    cJSON_Delete(item);

    /* non-ASCII UTF-8 identifier */
    item = cJSON_ParseJSON5("{\xC3\xA9: 1}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "\xC3\xA9")->valueint);
    cJSON_Delete(item);

    /* reserved words are valid keys */
    item = cJSON_ParseJSON5("{null: 1, true: 2, false: 3}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "null")->valueint);
    TEST_ASSERT_EQUAL_INT(2, get_item(item, "true")->valueint);
    TEST_ASSERT_EQUAL_INT(3, get_item(item, "false")->valueint);
    cJSON_Delete(item);
}

static void parse_json5_should_parse_single_quoted_strings(void)
{
    cJSON *item = NULL;

    item = cJSON_ParseJSON5("'hello'");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_STRING("hello", item->valuestring);
    cJSON_Delete(item);

    item = cJSON_ParseJSON5("{'key': 'it\\'s', \"double\": 'a\"b'}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_STRING("it's", get_item(item, "key")->valuestring);
    TEST_ASSERT_EQUAL_STRING("a\"b", get_item(item, "double")->valuestring);
    cJSON_Delete(item);
}

static void parse_json5_should_parse_string_escapes(void)
{
    cJSON *item = NULL;

    item = cJSON_ParseJSON5("'\\x41\\u0042\\v'");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_STRING("AB\v", item->valuestring);
    cJSON_Delete(item);

    item = cJSON_ParseJSON5("'a\\\nb'");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_STRING("ab", item->valuestring);
    cJSON_Delete(item);

    /* JSON5 allows escaping arbitrary non-digit characters */
    item = cJSON_ParseJSON5("'\\a'");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_STRING("a", item->valuestring);
    cJSON_Delete(item);

    /* ... including non-ASCII characters */
    item = cJSON_ParseJSON5("'\\\xE2\x82\xAC'");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_STRING("\xE2\x82\xAC", item->valuestring);
    cJSON_Delete(item);
}

static void parse_json5_should_parse_trailing_commas(void)
{
    cJSON *item = NULL;

    item = cJSON_ParseJSON5("[1, 2, 3,]");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(3, cJSON_GetArraySize(item));
    cJSON_Delete(item);

    item = cJSON_ParseJSON5("{a: 1, b: 2,}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(2, cJSON_GetArraySize(item));
    cJSON_Delete(item);

    item = cJSON_ParseJSON5("{\n  a: 1,\n  b: 2,\n}");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(2, cJSON_GetArraySize(item));
    cJSON_Delete(item);
}

static void parse_json5_should_parse_numbers(void)
{
    cJSON *item = NULL;

    item = cJSON_ParseJSON5("[+1, -2, .5, 5., 1.e2]");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, cJSON_GetArrayItem(item, 0)->valueint);
    TEST_ASSERT_EQUAL_INT(-2, cJSON_GetArrayItem(item, 1)->valueint);
    TEST_ASSERT_EQUAL_DOUBLE(0.5, cJSON_GetArrayItem(item, 2)->valuedouble);
    TEST_ASSERT_EQUAL_DOUBLE(5.0, cJSON_GetArrayItem(item, 3)->valuedouble);
    TEST_ASSERT_EQUAL_DOUBLE(100.0, cJSON_GetArrayItem(item, 4)->valuedouble);
    cJSON_Delete(item);

    item = cJSON_ParseJSON5("[0x1F, 0X10, -0x10, +0xff]");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(31, cJSON_GetArrayItem(item, 0)->valueint);
    TEST_ASSERT_EQUAL_INT(16, cJSON_GetArrayItem(item, 1)->valueint);
    TEST_ASSERT_EQUAL_INT(-16, cJSON_GetArrayItem(item, 2)->valueint);
    TEST_ASSERT_EQUAL_INT(255, cJSON_GetArrayItem(item, 3)->valueint);
    cJSON_Delete(item);

    item = cJSON_ParseJSON5("[Infinity, -Infinity, NaN, -NaN]");
    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_TRUE(isinf(cJSON_GetArrayItem(item, 0)->valuedouble));
    TEST_ASSERT_TRUE(cJSON_GetArrayItem(item, 0)->valuedouble > 0);
    TEST_ASSERT_TRUE(isinf(cJSON_GetArrayItem(item, 1)->valuedouble));
    TEST_ASSERT_TRUE(cJSON_GetArrayItem(item, 1)->valuedouble < 0);
    TEST_ASSERT_TRUE(isnan(cJSON_GetArrayItem(item, 2)->valuedouble));
    TEST_ASSERT_TRUE(isnan(cJSON_GetArrayItem(item, 3)->valuedouble));
    cJSON_Delete(item);
}

static void parse_json5_should_parse_unicode_whitespace(void)
{
    /* U+00A0, U+2028, U+FEFF */
    assert_parse_json5("\xC2\xA0{\xC2\xA0""a\xC2\xA0:\xC2\xA0""1\xC2\xA0}\xC2\xA0");
    assert_parse_json5("\xEF\xBB\xBF{\"a\":1}");
    assert_parse_json5("{\xE2\x80\xA8\"a\": 1\xE2\x80\xA9}");
}

static void parse_json5_should_require_null_termination(void)
{
    const char *end = NULL;
    cJSON *item = cJSON_ParseJSON5WithOpts("{\"a\": 1} // trailing\n", &end, 1);

    TEST_ASSERT_NOT_NULL(item);
    TEST_ASSERT_EQUAL_INT(1, get_item(item, "a")->valueint);
    TEST_ASSERT_EQUAL_INT(0, *end);
    cJSON_Delete(item);

    item = cJSON_ParseJSON5WithOpts("{\"a\": 1} garbage", &end, 1);
    TEST_ASSERT_NULL(item);

    /* a trailing block comment is fine */
    item = cJSON_ParseJSON5WithOpts("null /* comment */", &end, 1);
    TEST_ASSERT_NOT_NULL(item);
    cJSON_Delete(item);

    /* an unterminated block comment is not */
    item = cJSON_ParseJSON5WithOpts("true /* unterminated", &end, 1);
    TEST_ASSERT_NULL(item);
}

static void parse_json5_should_reject_invalid_input(void)
{
    assert_not_parse_json5("{a: 0x}");
    assert_not_parse_json5("{a: 1,,}");
    assert_not_parse_json5("[1,,]");
    assert_not_parse_json5("{a: 'unterminated}");
    assert_not_parse_json5("/* unterminated");
    assert_not_parse_json5("{a: 1");
    assert_not_parse_json5("{1: 2}");
    assert_not_parse_json5("'\\1'");
    assert_not_parse_json5("[01]");
    assert_not_parse_json5("[00]");
    assert_not_parse_json5("\"foo\nbar\"");
}

static void json_parser_should_stay_strict(void)
{
    TEST_ASSERT_NULL(cJSON_Parse("// comment\n{}"));
    TEST_ASSERT_NULL(cJSON_Parse("{a: 1}"));
    TEST_ASSERT_NULL(cJSON_Parse("[1,]"));
    TEST_ASSERT_NULL(cJSON_Parse("'string'"));
    TEST_ASSERT_NULL(cJSON_Parse("+1"));
    TEST_ASSERT_NULL(cJSON_Parse("[0x10]"));
    TEST_ASSERT_NULL(cJSON_Parse("Infinity"));
}

static void parse_json5_should_produce_normal_json_output(void)
{
    cJSON *item = cJSON_ParseJSON5("{a: 1, b: ['x',],}");
    char *printed = NULL;

    TEST_ASSERT_NOT_NULL(item);
    printed = cJSON_PrintUnformatted(item);
    TEST_ASSERT_NOT_NULL(printed);
    TEST_ASSERT_EQUAL_STRING("{\"a\":1,\"b\":[\"x\"]}", printed);

    free(printed);
    cJSON_Delete(item);
}

#endif /* CJSON_JSON5 */

int CJSON_CDECL main(void)
{
    UNITY_BEGIN();
#if CJSON_JSON5
    RUN_TEST(parse_json5_should_parse_comments);
    RUN_TEST(parse_json5_should_parse_unquoted_keys);
    RUN_TEST(parse_json5_should_parse_single_quoted_strings);
    RUN_TEST(parse_json5_should_parse_string_escapes);
    RUN_TEST(parse_json5_should_parse_trailing_commas);
    RUN_TEST(parse_json5_should_parse_numbers);
    RUN_TEST(parse_json5_should_parse_unicode_whitespace);
    RUN_TEST(parse_json5_should_require_null_termination);
    RUN_TEST(parse_json5_should_reject_invalid_input);
    RUN_TEST(json_parser_should_stay_strict);
    RUN_TEST(parse_json5_should_produce_normal_json_output);
#endif
    return UNITY_END();
}
