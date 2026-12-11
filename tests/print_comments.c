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

#if CJSON_COMMENTS

static int contains(const char *text, const char *needle)
{
    return strstr(text, needle) != NULL;
}

static void print_comments_should_round_trip_jsonc(void)
{
    const char *json = "{\"a\": 1 /* first */, // second\n \"b\": [2, /* third */ 3]}";
    cJSON *item = cJSON_ParseJSONC(json);
    char *formatted = NULL;
    char *compact = NULL;

    TEST_ASSERT_NOT_NULL(item);

    formatted = cJSON_Print(item);
    TEST_ASSERT_NOT_NULL(formatted);
    TEST_ASSERT_TRUE(contains(formatted, "/* first */"));
    TEST_ASSERT_TRUE(contains(formatted, "// second"));
    TEST_ASSERT_TRUE(contains(formatted, "/* third */"));

    /* the printed document still parses and keeps the comments */
    {
        cJSON *reparsed = cJSON_ParseJSONC(formatted);
        char *again = NULL;
        TEST_ASSERT_NOT_NULL(reparsed);
        again = cJSON_Print(reparsed);
        TEST_ASSERT_NOT_NULL(again);
        TEST_ASSERT_TRUE(contains(again, "/* first */"));
        TEST_ASSERT_TRUE(contains(again, "// second"));
        TEST_ASSERT_TRUE(contains(again, "/* third */"));
        cJSON_free(again);
        cJSON_Delete(reparsed);
    }

    compact = cJSON_PrintUnformatted(item);
    TEST_ASSERT_NOT_NULL(compact);
    TEST_ASSERT_EQUAL_STRING("{\"a\":1,\"b\":[2,3]}", compact);
    TEST_ASSERT_NULL(strchr(compact, '/'));

    /* the compact output is strict JSON again */
    {
        cJSON *strict = cJSON_Parse(compact);
        TEST_ASSERT_NOT_NULL(strict);
        cJSON_Delete(strict);
    }

    cJSON_free(compact);
    cJSON_free(formatted);
    cJSON_Delete(item);
}

static void print_comments_should_round_trip_json5(void)
{
    cJSON *item = cJSON_ParseJSON5("{a: 1 // json5\n}");
    char *formatted = NULL;

    TEST_ASSERT_NOT_NULL(item);
    formatted = cJSON_Print(item);
    TEST_ASSERT_NOT_NULL(formatted);
    TEST_ASSERT_TRUE(contains(formatted, "// json5"));

    cJSON_free(formatted);
    cJSON_Delete(item);
}

static void print_comments_should_keep_top_level_comments(void)
{
    cJSON *item = cJSON_ParseJSONCWithOpts("// lead\n{\"a\": 1} // tail", NULL, 1);
    char *formatted = NULL;

    TEST_ASSERT_NOT_NULL(item);
    formatted = cJSON_Print(item);
    TEST_ASSERT_NOT_NULL(formatted);
    TEST_ASSERT_TRUE(contains(formatted, "// lead"));
    TEST_ASSERT_TRUE(contains(formatted, "// tail"));

    cJSON_free(formatted);
    cJSON_Delete(item);
}

static void print_comments_should_keep_comments_in_empty_containers(void)
{
    cJSON *array = cJSON_ParseJSONC("[ // only\n]");
    cJSON *object = cJSON_ParseJSONC("{ /* empty */ }");
    char *printed = NULL;

    TEST_ASSERT_NOT_NULL(array);
    TEST_ASSERT_NOT_NULL(object);

    printed = cJSON_Print(array);
    TEST_ASSERT_NOT_NULL(printed);
    TEST_ASSERT_TRUE(contains(printed, "// only"));
    cJSON_free(printed);

    printed = cJSON_Print(object);
    TEST_ASSERT_NOT_NULL(printed);
    TEST_ASSERT_TRUE(contains(printed, "/* empty */"));
    cJSON_free(printed);

    /* and the compact form still has no comments */
    printed = cJSON_PrintUnformatted(array);
    TEST_ASSERT_NOT_NULL(printed);
    TEST_ASSERT_EQUAL_STRING("[]", printed);
    cJSON_free(printed);

    cJSON_Delete(array);
    cJSON_Delete(object);
}

static void print_comments_should_print_created_comments(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *number = cJSON_CreateNumber(1);
    char *formatted = NULL;
    char *compact = NULL;
    char *buffered = NULL;

    TEST_ASSERT_NOT_NULL(root);
    TEST_ASSERT_NOT_NULL(number);
    cJSON_AddItemToObject(root, "a", number);

    TEST_ASSERT_EQUAL_INT(1, cJSON_AddCommentBefore(number, "before"));
    TEST_ASSERT_EQUAL_INT(1, cJSON_AddCommentAfter(number, "// after"));
    TEST_ASSERT_EQUAL_INT(1, cJSON_AddCommentInside(root, "/* tail */"));

    formatted = cJSON_Print(root);
    TEST_ASSERT_NOT_NULL(formatted);
    TEST_ASSERT_TRUE(contains(formatted, "// before"));
    TEST_ASSERT_TRUE(contains(formatted, "// after"));
    TEST_ASSERT_TRUE(contains(formatted, "/* tail */"));

    compact = cJSON_PrintUnformatted(root);
    TEST_ASSERT_NOT_NULL(compact);
    TEST_ASSERT_EQUAL_STRING("{\"a\":1}", compact);

    buffered = cJSON_PrintBuffered(root, 1, 1);
    TEST_ASSERT_NOT_NULL(buffered);
    TEST_ASSERT_TRUE(contains(buffered, "// before"));
    cJSON_free(buffered);

    buffered = cJSON_PrintBuffered(root, 1, 0);
    TEST_ASSERT_NOT_NULL(buffered);
    TEST_ASSERT_EQUAL_STRING("{\"a\":1}", buffered);
    cJSON_free(buffered);

    cJSON_free(compact);
    cJSON_free(formatted);
    cJSON_Delete(root);
}

static void print_comments_should_validate_input(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *number = cJSON_CreateNumber(1);
    cJSON_AddItemToObject(root, "a", number);

    TEST_ASSERT_EQUAL_INT(0, cJSON_AddCommentBefore(NULL, "text"));
    TEST_ASSERT_EQUAL_INT(0, cJSON_AddCommentBefore(root, NULL));
    TEST_ASSERT_EQUAL_INT(0, cJSON_AddCommentBefore(root, ""));
    TEST_ASSERT_EQUAL_INT(0, cJSON_AddCommentBefore(root, "line\nbreak"));
    TEST_ASSERT_EQUAL_INT(0, cJSON_AddCommentBefore(root, "/* unterminated"));
    TEST_ASSERT_EQUAL_INT(1, cJSON_AddCommentBefore(root, "/* terminated */"));
    TEST_ASSERT_EQUAL_INT(0, cJSON_AddCommentInside(number, "not a container"));

    cJSON_Delete(root);
}

static void print_comments_should_survive_duplicate(void)
{
    cJSON *item = cJSON_ParseJSONC("// keep me\n{\"a\": 1}");
    cJSON *copy = NULL;
    char *printed = NULL;

    TEST_ASSERT_NOT_NULL(item);
    copy = cJSON_Duplicate(item, 1);
    TEST_ASSERT_NOT_NULL(copy);

    cJSON_Delete(item);

    printed = cJSON_Print(copy);
    TEST_ASSERT_NOT_NULL(printed);
    TEST_ASSERT_TRUE(contains(printed, "// keep me"));

    cJSON_free(printed);
    cJSON_Delete(copy);
}

#endif /* CJSON_COMMENTS */

int CJSON_CDECL main(void)
{
    UNITY_BEGIN();
#if CJSON_COMMENTS
    RUN_TEST(print_comments_should_round_trip_jsonc);
    RUN_TEST(print_comments_should_round_trip_json5);
    RUN_TEST(print_comments_should_keep_top_level_comments);
    RUN_TEST(print_comments_should_keep_comments_in_empty_containers);
    RUN_TEST(print_comments_should_print_created_comments);
    RUN_TEST(print_comments_should_validate_input);
    RUN_TEST(print_comments_should_survive_duplicate);
#endif
    return UNITY_END();
}
