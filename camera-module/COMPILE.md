# Camera-App 编译说明

## 项目信息
- **项目名称**：camera-app
- **项目路径**：`/home/st/jz/1024/Zeratul_T41_Release_20230821/Software/userland/7.2.0/imp-t41/samples/camera-module`
- **编译脚本**：`build.sh`

## 编译步骤

### 1. 进入项目目录
```bash
cd /home/st/jz/1024/Zeratul_T41_Release_20230821/Software/userland/7.2.0/imp-t41/samples/camera-module
```

### 2. 运行编译脚本
```bash
./build.sh
```

### 3. 编译过程
编译脚本会执行以下步骤：
1. **清理**：删除之前的编译结果
2. **编译**：
   - `src/camera-extra.c` (主源码文件)
   - `src/myapp.c` (辅助源码文件)
3. **链接**：生成可执行文件 `camera-app`
4. **剥离**：剥离符号，减小文件大小

### 4. 验证结果
编译成功后，会显示以下信息：
```
========================================
编译完成！
可执行文件已生成: camera-app
-rwxrwxr-x 1 st st 165924 2月  12 10:09 camera-app
========================================
使用方法: ./camera-app
========================================
```

## 依赖项

### 交叉编译器
- **编译器**：`mips-linux-gnu-gcc`
- **设置**：已在 `build.sh` 中配置

### SDK 库文件
- **路径**：`../../lib/uclibc`
- **必需库**：
  - `libimp.a`
  - `libalog.a`

### 外部库
- **libcurl**：`/home/st/curl_76/curl/lib`
- **libcjson**：`/home/st/curl_76/curl/lib`

### 头文件路径
- `../../include`
- `include`
- `/home/st/curl_76/curl/include`

## 编译配置

### 编译选项
```bash
CFLAGS="-I../../include -Iinclude -O2 -Wall -march=mips32r2 -ffunction-sections -fdata-sections -I/home/st/curl_76/curl/include -Wparentheses -muclibc"
```

### 链接选项
```bash
LDFLAG="-muclibc -Wl,--gc-sections"
```

### 链接库
```bash
LIBS="${SDK_LIB_DIR}/libimp.a ${SDK_LIB_DIR}/libalog.a"
```

### 最终链接命令
```bash
${CC} ${CFLAGS} ${LDFLAG} -o ${target} camera-extra.o myapp.o ${LIBS} -lpthread -lm -lrt -L/home/st/curl_76/curl/lib -lcurl -L/home/st/curl_76/curl/lib -lcjson
```

## 常见问题及解决方案

### 1. 缺少依赖库
**错误信息**：
```
mips-linux-gnu-gcc: error: ../lib/uclibc/libimp.a: No such file or directory
```

**解决方案**：
- 确保 SDK 库文件存在于 `../../lib/uclibc` 目录
- 检查库文件是否正确安装

### 2. 变量重复定义
**错误信息**：
```
error: redefinition of 'shell_args'
```

**解决方案**：
- 重命名重复的变量名
- 确保在同一作用域内变量名唯一

### 3. 编译权限
**错误信息**：
```
Permission denied
```

**解决方案**：
- 给编译脚本添加执行权限：
  ```bash
  chmod +x build.sh
  ```

### 4. 交叉编译器不存在
**错误信息**：
```
Command not found: mips-linux-gnu-gcc
```

**解决方案**：
- 安装或配置交叉编译器
- 确保编译器在 PATH 环境变量中

## 运行方法
编译成功后，可直接运行生成的可执行文件：

```bash
./camera-app
```

## 注意事项
1. **路径配置**：所有路径都是相对于项目目录的相对路径
2. **依赖版本**：确保使用正确版本的依赖库
3. **编译环境**：需要在支持 MIPS 交叉编译的环境中执行
4. **权限设置**：确保有足够的权限读写文件和执行命令

## 历史记录
- **创建日期**：2026-02-12
- **最后更新**：2026-02-12
- **编译验证**：已使用 `build.sh` 成功编译
- **可执行文件**：`camera-app` (165924 字节)
