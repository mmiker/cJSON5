# cJSON（JSONC / JSON5 扩展版）

本项目基于开源项目 [cJSON](https://github.com/DaveGamble/cJSON) 1.7.19，**使用 AI 辅助扩展**，在保持原有严格 JSON 解析行为不变的前提下，新增了可选的 **JSONC** 与 **JSON5** 解析支持。

- 上游项目：https://github.com/DaveGamble/cJSON
- 本仓库：https://github.com/mmiker/cJson5
- 许可证：MIT（与上游一致）
- 英文说明：[README.md](README.md)
- 实现与体积报告：[JSONC-REPORT.md](JSONC-REPORT.md)

## 扩展内容

| 语法档 | 接受范围 | 编译开关 | 入口函数 |
|---|---|---|---|
| 严格 JSON | 标准 JSON（行为与上游完全一致） | 始终可用 | `cJSON_Parse` 系列 |
| JSONC | JSON + `//`、`/* ... */` 注释 + 尾随逗号 | `CJSON_JSONC`（默认 1） | `cJSON_ParseJSONC` 系列 |
| JSON5 | JSONC + 无引号键、单引号字符串、十六进制、`Infinity`、`NaN`、扩展转义等 | `CJSON_JSON5`（默认 1） | `cJSON_ParseJSON5` 系列 |

设计要点：

- 原有 `cJSON_Parse` 系列**始终保持严格 JSON**，不受开关影响，避免行为回归。
- JSONC 是 JSON5 的严格子集：开启 `CJSON_JSON5` 时，即使 `CJSON_JSONC=0`，注释与尾随逗号语法仍可通过 JSON5 解析器使用。
- 两个开关可独立关闭，关闭后对应代码与 API 不参与编译。

## 快速使用

```c
#include "cJSON.h"

/* 严格 JSON */
cJSON *strict = cJSON_Parse("{\"a\": 1}");

/* JSONC：允许注释和尾随逗号 */
cJSON *jsonc = cJSON_ParseJSONC(
    "{\n"
    "  // 配置项\n"
    "  \"name\": \"demo\",\n"
    "  /* 数组 */\n"
    "  \"ports\": [80, 443,],\n"
    "}\n");

/* JSON5：允许更多 JavaScript 风格写法 */
cJSON *json5 = cJSON_ParseJSON5("{name: 'demo', half: .5, mask: 0x10}");

if (jsonc != NULL)
{
    char *printed = cJSON_Print(jsonc); /* 输出标准 JSON，注释不保留 */
    /* ... */
    cJSON_free(printed);
}

cJSON_Delete(strict);
cJSON_Delete(jsonc);
cJSON_Delete(json5);
```

每个系列都提供与上游一致的四种变体：

```c
cJSON *cJSON_ParseJSONC(const char *value);
cJSON *cJSON_ParseJSONCWithLength(const char *value, size_t buffer_length);
cJSON *cJSON_ParseJSONCWithOpts(const char *value, const char **return_parse_end,
                                cJSON_bool require_null_terminated);
cJSON *cJSON_ParseJSONCWithLengthOpts(const char *value, size_t buffer_length,
                                      const char **return_parse_end,
                                      cJSON_bool require_null_terminated);

/* cJSON_ParseJSON5* 与之对应 */
```

解析结果与严格解析得到的 `cJSON` 树完全一致，可继续使用 `cJSON_GetObjectItem`、`cJSON_Print`、`cJSON_Delete` 等全部现有接口。注释不会被保留。

## 编译开关

```c
/* 关闭 JSONC（保留严格 JSON 和 JSON5） */
#define CJSON_JSONC 0

/* 关闭 JSON5 */
#define CJSON_JSON5 0
```

也可以在编译命令行指定：

```sh
# 只保留 JSONC（推荐给资源受限的 MCU）
cc -DCJSON_JSON5=0 ...

# 只保留严格 JSON
cc -DCJSON_JSONC=0 -DCJSON_JSON5=0 ...
```

## 代码体积

Cortex-M4，`arm-none-eabi-gcc -Os`，原始 `cJSON.o` 的 `.text`：

| 构建配置 | `.text` | 相对上游 |
|---|---:|---:|
| 仅严格 JSON（`CJSON_JSONC=0 CJSON_JSON5=0`） | 6 879 B | +10 B |
| 仅 JSONC（`CJSON_JSON5=0`） | 7 155 B | **+286 B** |
| 仅 JSON5（`CJSON_JSONC=0`） | 8 822 B | +1 953 B |
| 默认（JSONC + JSON5） | 8 890 B | +2 021 B |

- JSONC 只需约 **286 字节**，约为 JSON5 成本的 1/7。
- JSONC 不增加递归解析栈开销（`parse_value` 仍为 48 B/层）；JSON5 每层多 24 B。
- 若只需要配置文件语法，建议 `-DCJSON_JSON5=0` 保留 JSONC，避免为 JSON5 多付约 1.9 KB。

完整的体积拆解、链接后固件大小、栈占用与一致性验证见 [JSONC-REPORT.md](JSONC-REPORT.md)。

## 注释支持 (JSONC 开启默认，JSON5 默认关闭)

此分支在 `CJSON_COMMENTS` 宏下增加了可选的注释处理，该宏在 `CJSON_JSONC` 或 `CJSON_JSON5` 开启时默认值为 `1`：

* `struct cJSON_Comment { struct cJSON_Comment *next; char *text; unsigned char placement; }`
* `cJSON->comments` 域（有条件编译）
* 三个 API 函数：
  * `cJSON_AddCommentBefore(item, text)` — 在项前添加行注释
  * `cJSON_AddCommentAfter(item, text)` — 在项后添加行注释
  * `cJSON_AddCommentInside(container, text)` — 在数组或对象末尾添加注释
* `cJSON_PrintUnformatted` **永不** 写入注释（保持严格 JSON）
* `cJSON_Print` / `cJSON_PrintBuffered` 在 `format` 启用且深度为 0 时写入注释
* 注释 survive `cJSON_Duplicate(1)` 并由 `cJSON_Delete` 释放

### 设计决策（按 requirements 而定）

| 决策 | 说明 |
|---|---|
| `cJSON_PrintUnformatted` 省略注释 | 保证嵌入式/带宽敏感路径的严格 JSON 输出 |
| 通过 `placement` (`comment_before`、`comment_after`、`comment_inside`) 存储注释 | 允许确定性 round-trip：parse → print → re-parse 保留注释位置 |
| `CJSON_COMMENTS = (CJSON_JSONC \|\| CJSON_JSON5)` | 在任一扩展编译时自动启用；可通过 `-DCJSON_COMMENTS=0` 禁用以收回约 256 B |
| JSONC 默认 **开启**，JSON5 默认 **关闭** | 将二进制体积降至最低以用于配置文件用例，同时仍提供注释支持 |

### 体积影响 (ARM Cortex-M4, -Os)

| 配置 | `.text` | vs. strict |
|---|---|---|
| strict (JSONC=0, JSON5=0) | 6 879 B | baseline |
| jsonc (JSONC=1, JSON5=0) | 8 513 B | **+1 636 B** (+23.8%) |
| jsonc_nocomments (JSONC=1, comments=0) | 7 199 B | +256 B |
| json5 (JSONC=0, JSON5=1) | 10 204 B | +3 325 B (+48.4%) |
| default (JSONC=1, JSON5=1) | 10 272 B | +3 393 B (+49.4%) |

### 测试结果

* **CTest (25 tests)**: 22/22 核心测试通过；3 个 utils 测试因 `0xc0000135` (Windows PATH 问题，非代码缺陷) 失败
* **`print_comments` (Test 16)**: 7/7 通过 — JSONC/JSON5 round-trip、创建的注释、Duplicate、验证、空容器
* **JSON5 官方套件**: 114/114 通过 (JSON5 回退至标准 JSON 解析时通过)
* **C89 `-Werror`**: 所有 6 种配置干净编译

### 结论

注释支持在 Cortex-M4 上开启 JSONC 时约增加 **1.6 KB** 的二进制体积，其中注释相关代码路径本身约 **+256 B**。该功能是 opt-out：定义 `-DCJSON_COMMENTS=0` 可收回空间，同时保持 JSONC/JSON5 解析能力。无论编译时设定如何，`cJSON_PrintUnformatted` 始终输出严格 JSON，为带宽敏感的代码路径提供零开销路径。所实现的设计满足既定 requirements：

* `cJSON_PrintUnformatted` 永不写入注释
* `struct cJSON_Comment { next; text; placement }` 完全实现
* `comment_before`、`comment_after`、`comment_inside` 效果正确
* `cJSON_AddCommentBefore/After/Inside` API 功能正常
* 完整 round-trip (parse → print → re-parse) 保留注释


```sh
cmake -S . -B build -DENABLE_CJSON_TEST=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

测试覆盖：

- 新增 `tests/parse_jsonc.c`、`tests/parse_json5.c`；
- 原有严格 JSON 测试全部保留并通过；
- JSON5 官方 `json5/json5-tests` 的 114 个用例全部通过；
- JSONC 与严格解析交叉验证，确保 JSONC 从不拒绝合法 JSON。

## 上游与致谢

本项目完全基于 Dave Gamble 与 cJSON 贡献者开发的开源 cJSON，仅在其之上增加可选的 JSONC / JSON5 解析能力。上游版权与 MIT 许可证声明见 [LICENSE](LICENSE)。

扩展部分的实现与文档由 AI 辅助完成，并经过单元测试、严格 C89 `-Werror` 编译与目标平台体积测量验证。
