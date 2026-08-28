# 测试音乐

本目录包含四首歌：

- `morning_light.wav`：晨光序曲
- `coastal_breeze.wav`：海岸微风
- `starlit_home.wav`：星夜归家
- `jay_chou_dao_xiang.wav`：周杰伦《稻香》（用户提供）

前三首为 44.1 kHz、16-bit、双声道 PCM WAV，由 `tools/generate_test_music.py`
程序化生成，不含外部采样或第三方音乐素材，可以随本项目自由使用、修改和分发。
《稻香》为 48 kHz、16-bit、双声道 WAV，实际文件名使用英文以兼容开发板文件系统；其版权仍归原权利人所有，仅按用户提供的本地素材使用。

如需重新生成：

```sh
python3 tools/generate_test_music.py
```
