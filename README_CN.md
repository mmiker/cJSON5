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

## 构建与测试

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
