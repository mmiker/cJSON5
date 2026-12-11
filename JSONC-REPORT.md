# cJSON JSONC 支持实现与体积评估报告

- 项目：cJSON 1.7.19 的 JSON5 分支（仓库 `cJson5`）
- 日期：2026-12-11
- 目标平台：Cortex-M4 / Thumb-2，`arm-none-eabi-gcc 15.3.1`，`-Os`
- 主机验证：Windows + MSYS2 UCRT64 `gcc 16.2.0`，CMake + Ninja

---

## 1. 背景与目标

原分支已经加入 JSON5 解析，但 JSON5 带来的 Flash 增量约 **+1.9 KB**，对资源受限的 MCU 偏重。
实际产品中大量配置文件只需要「注释 + 尾随逗号」，并不需要单引号、无引号键、十六进制、`Infinity`/`NaN`。
因此新增一个中间档 **JSONC**：

| 语法档 | 接受范围 |
|---|---|
| 严格 JSON（原有 `cJSON_Parse*`） | 标准 JSON |
| **JSONC（本次新增）** | JSON + `//`、`/* */` 注释 + 尾随逗号 |
| JSON5（已有） | JSONC + 其余 JavaScript 扩展 |

硬性约束：

1. 现有 `cJSON_Parse*` 的行为完全不变，仍为严格 JSON。
2. JSONC 不得接受任何 JSON5 专有扩展（单引号、无引号键、十六进制、`+1`、`.5`、`Infinity`、`NaN`、`\xHH`、`\v`、行继续等）。
3. 提供显式 API 和编译期开关，风格与 `CJSON_JSON5` 一致。
4. JSON5 必须是 JSONC 的超集：开启 JSON5 时注释/尾逗号仍然可用。

---

## 2. 设计

### 2.1 编译开关

`cJSON.h` 中新增（默认开启，与原 `CJSON_JSON5` 同风格）：

```c
#ifndef CJSON_JSONC
#define CJSON_JSONC 1
#endif
```

`cJSON.c` 内部使用派生宏，避免开启 JSON5 时还要重复定义：

```c
/* JSON5 是 JSONC 的超集：开启 JSON5 即隐含注释与尾逗号语法 */
#define CJSON_HAS_JSONC (CJSON_JSONC || CJSON_JSON5)
```

| 开关组合 | 严格 JSON | JSONC 语法 | `cJSON_ParseJSONC` | JSON5 语法 | `cJSON_ParseJSON5` |
|---|---|---|---|---|---|
| `CJSON_JSONC=0 CJSON_JSON5=0` | ✓ | ✗ | ✗ | ✗ | ✗ |
| `CJSON_JSON5=0`（默认 JSONC=1） | ✓ | ✓ | ✓ | ✗ | ✗ |
| `CJSON_JSONC=0`（默认 JSON5=1） | ✓ | ✓（经 JSON5） | ✗ | ✓ | ✓ |
| 默认（两者皆 1） | ✓ | ✓ | ✓ | ✓ | ✓ |

### 2.2 公开 API

```c
#if CJSON_JSONC
CJSON_PUBLIC(cJSON *) cJSON_ParseJSONC(const char *value);
CJSON_PUBLIC(cJSON *) cJSON_ParseJSONCWithLength(const char *value, size_t buffer_length);
CJSON_PUBLIC(cJSON *) cJSON_ParseJSONCWithOpts(const char *value, const char **return_parse_end,
                                               cJSON_bool require_null_terminated);
CJSON_PUBLIC(cJSON *) cJSON_ParseJSONCWithLengthOpts(const char *value, size_t buffer_length,
                                                     const char **return_parse_end,
                                                     cJSON_bool require_null_terminated);
#endif
```

与 `cJSON_Parse` 家族一一对应，便于替换；返回的 `cJSON` 树与严格解析结果完全一致，注释不保留，`cJSON_Print*` 输出标准 JSON。

### 2.3 内部语法状态

原来的 `parse_buffer` 只有布尔量：

```c
cJSON_bool json5;
```

改为三态字节，且**不改变结构体大小**：

```c
enum { syntax_json = 0, syntax_jsonc = 1, syntax_json5 = 2 };

typedef struct {
    ...
    unsigned char syntax;  /* syntax_json / syntax_jsonc / syntax_json5 */
} parse_buffer;
```

选择 `unsigned char` 而非枚举类型的原因：

- `cJSON_bool` 为 `int`（4 字节），改成 1 字节后由尾部填充补齐，ARM32 上 `sizeof(parse_buffer)` 仍为 32 字节；
- 测试和内部初始化使用的位置初始化列表 `{ 0, 0, 0, 0, { 0, 0, 0 }, 0 }` 无需修改。

### 2.4 特性门控

解析器中每个扩展点按语法档位判断，而不是简单布尔：

| 特性 | 门控条件 | 代码位置 |
|---|---|---|
| 行注释 / 块注释 | `CJSON_HAS_JSONC` + `syntax != syntax_json` | `buffer_skip_whitespace` |
| 数组尾随逗号 | `CJSON_HAS_JSONC` + `syntax != syntax_json` | `parse_array` |
| 对象尾随逗号 | `CJSON_HAS_JSONC` + `syntax != syntax_json` | `parse_object` |
| 单引号字符串 | `CJSON_JSON5` + `syntax == syntax_json5` | `parse_string` |
| 单引号作为对象键 | `CJSON_JSON5` + `syntax == syntax_json5` | `parse_object` |
| 无引号键 / 保留字键 | `CJSON_JSON5` + `syntax == syntax_json5` | `parse_object` |
| 十六进制 / `+` / `.5` / `Infinity` / `NaN` | `CJSON_JSON5` + `syntax == syntax_json5` | `parse_value` / `parse_json5_number` |
| `\xHH`、`\v`、`\0`、行继续等转义 | `CJSON_JSON5` + `syntax == syntax_json5` | `parse_string` |
| U+2028/U+2029 等 JSON5 空白 | `CJSON_JSON5` + `syntax == syntax_json5` | `buffer_skip_whitespace` |

行注释终止符判断被提取为共享函数 `is_line_terminator()`（CR、LF、U+2028、U+2029），由 JSONC 与 JSON5 共用，避免重复代码。

---

## 3. 代码改动

| 文件 | 改动 |
|---|---|
| `cJSON.h` | 新增 `CJSON_JSONC` 开关；4 个 `cJSON_ParseJSONC*` 声明（约 +20 行） |
| `cJSON.c` | `CJSON_HAS_JSONC`、三态 `syntax` 枚举、门控改写、4 个包装函数（JSONC 相关约 +50 行；整个 diff 含 JSON5 共 +750/−46） |
| `tests/parse_jsonc.c` | 新增 8 个测试（199 行，不进入固件） |
| `tests/CMakeLists.txt` | 注册 `parse_jsonc` |
| `README.md` | 新增「Parsing JSONC」章节与目录项（+26 行） |
| `CHANGELOG.md` | Unreleased 增加 JSONC 条目 |

> 说明：工作区中 JSON5 与 JSONC 的改动都在同一个未提交 diff 内，`git diff --stat` 的 `cJSON.c +750/−46` 是两者合计；上表中的 JSONC 增量是拆分后的估计值。

---

## 4. 体积测量

### 4.1 测量方法

```
arm-none-eabi-gcc -c -mcpu=cortex-m4 -mthumb -Os -std=c99 \
  -ffunction-sections -fdata-sections -fno-common -I<cJSON 目录> cJSON.c
arm-none-eabi-size <obj>
```

- 基线：`git show` 取出的原始 `cJSON.c` / `cJSON.h`（未含任何 JSON5/JSONC 改动）。
- 每种配置单独编译，避免宏缓存影响。

### 4.2 `-Os` 目标文件体积

| 构建配置 | `.text` | 相对原版 | `.data` | `.bss` |
|---|---:|---:|---:|---:|
| 原版 cJSON 1.7.19 | 6 869 | — | 12 | 23 |
| `-DCJSON_JSONC=0 -DCJSON_JSON5=0` | 6 879 | +10 | 12 | 23 |
| `-DCJSON_JSON5=0`（仅 JSONC） | 7 155 | **+286** | 12 | 23 |
| `-DCJSON_JSONC=0`（仅 JSON5） | 8 822 | +1 953 | 12 | 23 |
| 默认（JSONC + JSON5） | 8 890 | +2 021 | 12 | 23 |

JSONC 的 286 字节拆解：

| 组成 | 字节 |
|---|---:|
| 注释（行/块 + 终止符判断）与尾逗号、三态比较 | ≈ 208 |
| 4 个 `cJSON_ParseJSONC*` 入口 | 68 |
| 合计 | 286 |

开启 JSON5 之后再加 JSONC 只多 **68 B**（仅 4 个 API 入口，语法代码已被 JSON5 共享）。
JSON5 全特性依旧约 **+1.9 KB**：**JSONC 大约是 JSON5 成本的 1/7。**

### 4.3 优化等级对比（`.text`）

| 配置 | `-O0` | `-Os` | `-O2` |
|---|---:|---:|---:|
| 严格 JSON | 14 413 | 6 879 | 9 654 |
| 仅 JSONC | 15 037 | 7 155 | 10 058 |
| 仅 JSON5 | 18 259 | 8 822 | 12 419 |
| JSONC 增量 | **+624** | **+276** | **+404** |
| JSON5 增量 | +3 846 | +1 943 | +2 765 |

JSONC 的增量始终在数百字节量级，而 JSON5 是 2~4 KB，两者不是一个量级。

> 注：不同批次采样中 JSON5 的 `-Os` 增量为 +1 929 ~ +1 953 B（宏组合/编译器版本差异），本报告统一采用同一批测量的 +1 953 B（8 822 − 6 869）。

### 4.4 链接后真实固件（`--gc-sections`）

用 `ld -r --gc-sections` 模拟最终固件的段回收：

```
arm-none-eabi-ld -r --gc-sections -u user_parse -u user_free [-u user_convert] \
  user.o cJSON.o -o linked.o
```

| 固件用法 | 全关 | 仅 JSONC | 默认（JSONC+JSON5） |
|---|---:|---:|---:|
| 只用 `cJSON_Parse` + `cJSON_Delete` | 1 789 | 1 997 | 3 664 |
| 用 `cJSON_ParseJSONC` + `cJSON_Delete` | — | 1 989 | — |
| `Parse` + `PrintUnformatted` + `Delete` | 3 458 | 3 666 | 5 333 |

结论：

- 固件保留 JSONC 能力但仍调用严格 `cJSON_Parse`：**+208 B（+11.6%）**。
- 实际调用 `cJSON_ParseJSONC`：1 989 B，与严格版几乎相同（+200 B）。
- 开启 JSON5：+1 875 B（+105%），且即使不调用 JSON5 API 也无法被 GC 回收——JSON5 分支被内联进共享的 `parse_value`。

---

## 5. 栈与 RAM

`-fstack-usage` 实测（字节）：

| 函数 | 严格 | JSONC | JSON5 |
|---|---:|---:|---:|
| `parse_value`（每层嵌套） | 48 | **48** | 72 |
| `buffer_skip_whitespace` | 12 | 16 | 20 |
| `parse_with_length_opts` | 64 | 64 | 64 |
| `parse_string` | 32 | 32 | 32 |
| `sizeof(parse_buffer)` | 32 | 32 | 32 |

- `.data` / `.bss` 完全不变（12 / 23）。
- **JSONC 不增加递归深度相关的栈开销**，只有空白跳过函数多 4 B。
- 相比之下 JSON5 每层嵌套多 24 B，深嵌套文档需额外预留栈。

---

## 6. 正确性验证

### 6.1 单元测试

```
cmake -S cJSON -B build-test -G Ninja -DENABLE_CJSON_TEST=ON \
      -DENABLE_CJSON_UTILS=ON -DENABLE_CUSTOM_COMPILER_FLAGS=OFF
cmake --build build-test
ctest --test-dir build-test
```

结果：**24/24 通过**（含新增的 8 个 JSONC 测试）。

`tests/parse_jsonc.c` 覆盖：

- 行注释、块注释、注释出现在值前/值后/字符串内（字符串内不当作注释）；
- 数组/对象尾随逗号、嵌套尾随逗号；
- 普通 JSON 仍可解析；
- 逐项拒绝 JSON5 扩展：无引号键、单引号键/字符串、`0x10`、`+1`、`.5`、`Infinity`、`NaN`、`\x41`、`\v`、`\0`、`\a`、行继续；
- 非法输入：未闭合块注释、连续逗号 `[1,,]`、`[,]`、`{,}`、缺少右括号；
- `require_null_terminated` 语义（含文件末尾无换行的行注释）；
- 严格 API 不接受注释/尾逗号；
- `cJSON_PrintUnformatted` 输出标准 JSON。

### 6.2 严格 C89 编译

```
gcc -std=c89 -pedantic -Wall -Wextra -Werror -Wstrict-prototypes \
    -Wwrite-strings -Wshadow -Winit-self -Wcast-align -Wformat=2 \
    -Wmissing-prototypes -Wstrict-overflow=2 -Wcast-qual -Wc++-compat \
    -Wundef -Wswitch-default -Wconversion -c cJSON.c
```

| 配置 | 结果 |
|---|---|
| 默认（JSONC=1, JSON5=1） | 通过 |
| `-DCJSON_JSON5=0`（仅 JSONC） | 通过 |
| `-DCJSON_JSONC=0`（仅 JSON5） | 通过 |
| `-DCJSON_JSONC=0 -DCJSON_JSON5=0` | 通过，且不残留 JSONC/JSON5 代码 |

用 `-DCJSON_JSON5=0` 单独构建 JSONC 测试 8/8 通过；用 `-DCJSON_JSONC=0` 单独构建 JSON5 测试 11/11 通过，确认两个开关相互独立。

### 6.3 JSON5 官方一致性测试

`json5/json5-tests` 共 114 个用例，`cJSON_ParseJSON5WithOpts(content, NULL, 1)`：

**114/114 通过**，说明引入 JSONC 三态逻辑后 JSON5 行为无回归。

### 6.4 JSONC ⊂ JSON5 交叉验证

对 114 个测试文件分别用严格解析和 JSONC 解析：

| 结果 | 数量 | 说明 |
|---|---:|---|
| 两者都通过 | 40 | 合法标准 JSON |
| 仅严格通过（JSONC 拒绝） | **0** | 违反超集契约的文件为 0 |
| 仅 JSONC 通过 | 14 | 全部是注释/尾逗号用例 |
| 两者都拒绝 | 68 | 非法用例 |

JSONC 独有的 14 个文件逐一核对：`trailing-comma-array.json5`、`trailing-comma-object.json5`、各类 `comment-*.json5`、`irregular-block-comment.json`、`valid-whitespace.json5` 等，**没有任何 JSON5 扩展泄漏**。
其中 `valid-whitespace.json5` 的扩展空白字符位于注释内部，属于合法 JSONC。

---

## 7. 复现步骤

```powershell
# 1. 主机单元测试
cmake -S cJSON -B build-test -G Ninja -DENABLE_CJSON_TEST=ON `
      -DENABLE_CJSON_UTILS=ON -DENABLE_CUSTOM_COMPILER_FLAGS=OFF
cmake --build build-test
ctest --test-dir build-test --output-on-failure

# 2. 严格 C89 编译（4 种开关组合）
gcc -std=c89 -pedantic -Wall -Wextra -Werror ... -c cJSON.c

# 3. ARM 体积测量
$TC = '<arm-none-eabi 工具链目录>'
& "$TC\arm-none-eabi-gcc.exe" -c -mcpu=cortex-m4 -mthumb -Os -std=c99 `
  -ffunction-sections -fdata-sections -fno-common -I cJSON `
  -DCJSON_JSON5=0 cJSON\cJSON.c -o jsonc.o
& "$tc\arm-none-eabi-size.exe" jsonc.o

# 4. 链接后体积
& "$tc\arm-none-eabi-ld.exe" -r --gc-sections -u user_parse -u user_free `
  user.o jsonc.o -o linked.o
```

> Windows 下 GCC 需要在精简后的 PATH 中运行（仅保留 MSYS2 的 bin 与系统目录），否则 `cc1` 可能崩溃。

---

## 8. 结论与选型建议

| 产品需求 | 推荐配置 | Flash 代价（Raw `.o`） | 链接后固件 |
|---|---|---:|---:|
| 只用标准 JSON | `-DCJSON_JSON5=0 -DCJSON_JSONC=0` | +10 B | 基线 |
| 配置文件需要注释/尾逗号 | `-DCJSON_JSON5=0`（保留 JSONC） | +286 B | +208 B |
| 需要完整 JSON5 | 默认 | +2 021 B | +1 875 B |

要点：

1. **JSONC 用约 208 字节语法代码 + 68 字节 API 换来注释与尾随逗号**，只有 JSON5 成本的约 1/7。
2. JSONC **不增加递归栈**（`parse_value` 仍为 48 B），对 MCU 友好；JSON5 每层多 24 B。
3. 若板上只需要 JSONC，**必须关闭 `CJSON_JSON5`**，否则会白付约 1.7 KB，且 GC 无法剔除。
4. JSON5 是 JSONC 的超集，两个开关可独立使用，开启 JSON5 时注释/尾逗号语法自动可用。
5. 现有 `cJSON_Parse*` 严格语义、JSON5 官方 114 个用例、全套 C89 `-Werror` 构建均无回归。

### 已知限制 / 后续

- 注释不被保留，解析后无法回写；如需保留需额外的注释节点类型，成本较高。
- JSONC 的 `//` 行注释按 CR/LF/U+2028/U+2029 终止，与 JSON5 一致。
- 当前改动尚未提交 git，建议按「JSON5 → JSONC → 测试/文档」拆分提交。
