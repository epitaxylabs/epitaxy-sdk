# Epitaxy SDK

[English](README.md) | 简体中文

**让 AI 写的固件在真实硬件上接受测试。** [Epitaxy](https://epitaxy.dev) 把你的固件烧录到一块真实的 ESP32-S3 开发板上，驱动并测量它的引脚，
再按照你的测试计划给出通过或失败，并附上每一项的实测数值。

![演示：AI 写的 ESP32-S3 固件可以编译，但在真实开发板上 LED 数据引脚的脉冲数是 0。接入开发板后，AI 找到了问题，修复后每秒 468,012 个脉冲。](docs/media/epitaxy-demo.gif)

编程智能体通过 MCP 使用它。它不绑定某个模型：只要你的工具支持 Streamable HTTP 方式的 MCP 就可以接入。

## 先试一下，不需要注册

服务器地址：`https://epitaxy.dev/mcp`

| 工具 | 接入方法 |
|---|---|
| Claude Code | `claude mcp add --transport http epitaxy https://epitaxy.dev/mcp` |
| Qwen Code | `qwen mcp add --transport http epitaxy https://epitaxy.dev/mcp` |
| Pi | `pi mcp add epitaxy --url https://epitaxy.dev/mcp` |
| Kimi Code | 在 `~/.kimi-code/mcp.json` 中加入下面的配置 |

```json
{
  "mcpServers": {
    "epitaxy": { "url": "https://epitaxy.dev/mcp" }
  }
}
```

然后对它说：

> 运行一个带有错误的 Epitaxy 示例，并告诉我测试发现了什么。

不注册时只能运行我们的示例固件，每天 3 次。

## 测试你自己的固件

1. 在 [epitaxy.dev](https://epitaxy.dev) 注册，打开 **Account → API keys → Create key**。免费版每月 30 次测试。
2. 把密钥放进请求头 `Authorization: Bearer <密钥>`。例如：

   ```bash
   export EPITAXY_API_KEY=fpu_...
   qwen mcp add --transport http epitaxy https://epitaxy.dev/mcp --header "Authorization: Bearer $EPITAXY_API_KEY"
   pi mcp add epitaxy --url https://epitaxy.dev/mcp --bearer-token-env-var EPITAXY_API_KEY
   ```

   Kimi Code 可以在配置中加入 `"bearerTokenEnvVar": "EPITAXY_API_KEY"`。
3. 然后对智能体说：

   > 为 ESP32-S3-DevKitC-1 写一个固件，在 GPIO4 上输出 50 Hz、脉宽 1.5 ms 的舵机信号。用 Epitaxy 在真实硬件上测试，直到测试通过。

## 目前的限制

- 只有一种开发板在线：兼容 DevKitC-1 的 ESP32-S3-N16R8（16 MB Flash，8 MB PSRAM），共 13 个引脚接到了测量设备。
- 测试在我们的开发板上进行，不是你自己的电路板。
- 服务器在中国大陆以外，网站和文档目前是英文的。

## 更多内容

- [完整文档（英文）](https://epitaxy.dev/docs/)
- [示例工程](examples/)
- Python：`pip install epitaxy`　TypeScript：`npm install @epitaxy/client`
- 问题和建议：[Discussions](https://github.com/epitaxylabs/epitaxy-sdk/discussions)，可以用中文

MIT 许可证，见 [LICENSE](LICENSE)。
