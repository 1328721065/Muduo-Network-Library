#!/bin/bash

# 只要有一步报错，脚本立刻停止
set -e

# 1. 创建专门的构建目录，保持源码干净
# 检查当前目录下是否存在 build 文件夹（`pwd` 会输出当前路径）
if [ ! -d `pwd`/build ]; then
    # 如果不存在，则创建它
    mkdir `pwd`/build
fi

# 2. 清理历史遗留，并进入构建
# 强制删除 build 目录下的所有内容（但保留 build 目录本身）
rm -rf `pwd`/build/*
# 进入 build 目录，然后执行 cmake .. 和 make（只有前一条成功才执行后一条）
cd `pwd`/build && cmake .. && make

# 3. 回到根目录，准备发布
cd ..

# 4. 把头文件拷贝到系统的 /usr/include/mymuduo 目录下 (外部可见的说明书)
# 检查系统头文件目录下是否有 mymuduo 子目录
if [ ! -d /usr/include/mymuduo ]; then 
    # 如果没有，用 sudo 创建它（需要管理员权限）
    sudo mkdir /usr/include/mymuduo
fi
# 将 src 下的所有 .h 头文件拷贝过去
sudo cp src/*.h /usr/include/mymuduo/

# 5. 把编译好的黑盒 .so 库拷贝到系统默认的动态库路径 /usr/lib 下
sudo cp build/libmymuduo.so /usr/lib/

# 6. 刷新系统动态库缓存，让操作系统新库！
sudo ldconfig

# 打印成功信息
echo "================================================="
echo "头文件路径: /usr/include/mymuduo/"
echo "动态库路径: /usr/lib/libmymuduo.so"
echo "外部项目编译时请加参数: -lmymuduo -lpthread"
echo "================================================="