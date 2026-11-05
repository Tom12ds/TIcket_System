#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Qt项目自动化编译和调试脚本
用法: 
  python build_and_test.py              # 只编译
  python build_and_test.py --run        # 编译并运行
  python build_and_test.py --watch      # 监视模式（未来功能）
"""

import os
import sys
import subprocess
import time
import json
import re
from pathlib import Path
from typing import Optional, Tuple, List

# 配置路径
SCRIPT_DIR = Path(__file__).parent.absolute()
PROJECT_DIR = SCRIPT_DIR
BUILD_DIR = PROJECT_DIR / "build" / "Desktop_Qt_5_15_2_MinGW_64_bit-Debug"
QMAKE_PATH = r"D:\qt\5.15.2\mingw81_64\bin\qmake.exe"
QT_BIN_DIR = r"D:\qt\5.15.2\mingw81_64\bin"
EXE_PATH = BUILD_DIR / "debug" / "Ticket_System_zero.exe"
ERROR_LOG = PROJECT_DIR / "build_errors.json"
BUILD_LOG = PROJECT_DIR / "build_output.txt"

class QtBuilder:
    def __init__(self):
        self.project_file = PROJECT_DIR / "Ticket_System_zero.pro"
        
    def setup_environment(self):
        """设置Qt环境变量"""
        qt_bin = Path(QT_BIN_DIR)
        if qt_bin.exists():
            env = os.environ.copy()
            # 将Qt的bin目录添加到PATH最前面
            current_path = env.get("PATH", "")
            env["PATH"] = str(qt_bin) + os.pathsep + current_path
            return env
        return os.environ.copy()
    
    def build(self) -> Tuple[bool, str, List[dict]]:
        """编译项目，返回(是否成功, 输出信息, 错误列表)"""
        env = self.setup_environment()
        errors = []
        
        print("=" * 70)
        print("开始编译项目...")
        print("=" * 70)
        print(f"项目目录: {PROJECT_DIR}")
        print(f"构建目录: {BUILD_DIR}")
        print(f"项目文件: {self.project_file}")
        
        # 确保构建目录存在
        BUILD_DIR.mkdir(parents=True, exist_ok=True)
        
        # 1. 运行 qmake
        print("\n[步骤 1/2] 运行 qmake...")
        qmake_cmd = [
            str(QMAKE_PATH), 
            str(self.project_file), 
            "-o", str(BUILD_DIR / "Makefile"),
            "-spec", "win32-g++", 
            "CONFIG+=debug", 
            "CONFIG+=qml_debug"
        ]
        
        try:
            result = subprocess.run(
                qmake_cmd,
                cwd=str(BUILD_DIR.parent),
                env=env,
                capture_output=True,
                text=True,
                encoding='utf-8',
                errors='ignore'
            )
            
            if result.returncode != 0:
                error_msg = result.stderr if result.stderr else result.stdout
                print(f"[X] qmake失败 (返回码: {result.returncode})")
                print(error_msg)
                errors.append({
                    "type": "qmake", 
                    "message": error_msg,
                    "returncode": result.returncode
                })
                return False, error_msg, errors
            print("[OK] qmake 成功")
            
        except FileNotFoundError:
            error_msg = f"找不到qmake: {QMAKE_PATH}\n请检查Qt安装路径是否正确"
            print(f"[X] {error_msg}")
            errors.append({"type": "qmake", "message": error_msg})
            return False, error_msg, errors
        except Exception as e:
            error_msg = f"qmake异常: {str(e)}"
            print(f"[X] {error_msg}")
            errors.append({"type": "qmake", "message": error_msg})
            return False, error_msg, errors
        
        # 2. 运行 make (使用mingw32-make)
        print("\n[步骤 2/2] 运行 make...")
        # 在Windows上，Qt通常使用mingw32-make
        make_exe = "mingw32-make.exe"
        make_cmd = [make_exe, "-f", str(BUILD_DIR / "Makefile.Debug")]
        
        try:
            # 保存完整的编译输出
            print(f"执行命令: {' '.join(make_cmd)}")
            print(f"工作目录: {BUILD_DIR}")
            
            result = subprocess.run(
                make_cmd,
                cwd=str(BUILD_DIR),
                env=env,
                capture_output=True,
                text=True,
                encoding='utf-8',
                errors='ignore'
            )
            
            output = result.stdout + result.stderr
            # 保存编译输出到文件
            with open(BUILD_LOG, 'w', encoding='utf-8') as f:
                f.write(output) 
            
            if result.returncode != 0:
                # 解析编译错误
                errors = self.parse_compile_errors(output)
                print(f"\n[X] 编译失败 (返回码: {result.returncode})")
                print(f"发现 {len(errors)} 个错误/警告\n")
                
                # 显示前10个错误
                for i, err in enumerate(errors[:10], 1):
                    file_display = err['file'].replace('\\', '/')
                    print(f"  [{i}] {file_display}:{err['line']}")
                    print(f"      {err['type']}: {err['message']}")
                
                if len(errors) > 10:
                    print(f"  ... 还有 {len(errors) - 10} 个错误/警告")
                print(f"\n完整编译输出已保存到: {BUILD_LOG}")
                
                return False, output, errors
            else:
                print("[OK] 编译成功！")
                print(f"可执行文件: {EXE_PATH}")
                return True, output, []
                
        except FileNotFoundError:
            error_msg = f"找不到make工具: {make_exe}\n请确保Qt的bin目录在PATH中"
            print(f"[X] {error_msg}")
            errors.append({"type": "make", "message": error_msg})
            return False, error_msg, errors
        except Exception as e:
            error_msg = f"make异常: {str(e)}"
            print(f"[X] {error_msg}")
            errors.append({"type": "make", "message": error_msg})
            return False, error_msg, errors
    
    def parse_compile_errors(self, output: str) -> List[dict]:
        """解析编译错误信息"""
        errors = []
        # 匹配格式: file.cpp:123:45: error: message
        # 或者: file.cpp:123: error: message
        pattern = r'([^:\s]+):(\d+):(?:\d+:)?\s*(error|warning|fatal error):\s*(.+)'
        
        for line in output.split('\n'):
            match = re.search(pattern, line)
            if match:
                file_path = match.group(1).strip()
                line_num = int(match.group(2))
                error_type = match.group(3)
                message = match.group(4).strip()
                
                # 转换为相对路径
                try:
                    abs_path = Path(file_path).resolve()
                    try:
                        rel_path = abs_path.relative_to(PROJECT_DIR)
                    except ValueError:
                        # 如果不在项目目录下，尝试相对于工作区根目录
                        rel_path = abs_path.relative_to(PROJECT_DIR.parent)
                except:
                    rel_path = Path(file_path)
                
                errors.append({
                    "file": str(rel_path).replace('\\', '/'),
                    "line": line_num,
                    "type": error_type,
                    "message": message,
                    "raw_line": line.strip()
                })
        
        return errors
    
    def run(self, timeout: int = None) -> Tuple[bool, str]:
        """运行编译后的程序，等待程序结束或用户中断"""
        if not EXE_PATH.exists():
            return False, f"[X] 可执行文件不存在: {EXE_PATH}"
        
        print("\n" + "=" * 70)
        print("运行程序...")
        print("=" * 70)
        print(f"程序路径: {EXE_PATH}")
        print(f"工作目录: {PROJECT_DIR}")
        print("\n程序窗口应该已经打开，你可以:")
        print("  - 查看程序效果")
        print("  - 测试功能")
        print("  - 关闭程序窗口，或者按 Ctrl+C 停止")
        print("-" * 70)
        
        try:
            # 启动GUI程序，不重定向输出，让程序正常显示窗口
            process = subprocess.Popen(
                [str(EXE_PATH)],
                cwd=str(PROJECT_DIR)
            )
            
            print(f"[OK] 程序已启动 (进程ID: {process.pid})")
            print("正在运行，等待程序退出或按 Ctrl+C 停止...\n")
            
            try:
                # 等待程序退出
                returncode = process.wait(timeout=timeout)
                if returncode == 0:
                    print("\n[OK] 程序正常退出")
                    return True, "程序正常退出"
                else:
                    print(f"\n[INFO] 程序退出，返回码: {returncode}")
                    return True, f"程序退出，返回码: {returncode}"
            except subprocess.TimeoutExpired:
                print(f"\n[WARN] 程序运行超时 ({timeout}秒)，正在终止...")
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                return False, f"程序运行超时"
            except KeyboardInterrupt:
                print("\n\n[INFO] 收到中断信号 (Ctrl+C)，正在停止程序...")
                process.terminate()
                try:
                    process.wait(timeout=3)
                    print("[OK] 程序已停止")
                except subprocess.TimeoutExpired:
                    print("[WARN] 程序未响应，强制终止...")
                    process.kill()
                    process.wait()
                    print("[OK] 程序已强制终止")
                return True, "用户中断"
            
        except FileNotFoundError:
            return False, f"找不到可执行文件: {EXE_PATH}"
        except Exception as e:
            return False, f"运行异常: {str(e)}"
    
    def save_errors(self, errors: List[dict]):
        """保存错误信息到JSON文件，供Cursor读取"""
        error_data = {
            "timestamp": time.strftime("%Y-%m-%d %H:%M:%S"),
            "project_dir": str(PROJECT_DIR),
            "build_dir": str(BUILD_DIR),
            "errors": errors,
            "error_count": len(errors)
        }
        
        with open(ERROR_LOG, 'w', encoding='utf-8') as f:
            json.dump(error_data, f, indent=2, ensure_ascii=False)
        
        print(f"\n[INFO] 错误信息已保存到: {ERROR_LOG}")
        if errors:
            print(f"   共 {len(errors)} 个错误/警告")


def main():
    import argparse
    parser = argparse.ArgumentParser(
        description='Qt项目自动化编译和测试脚本',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
使用示例:
  python build_and_test.py              # 编译并运行程序（默认）
  python build_and_test.py --no-run     # 只编译，不运行程序
  python build_and_test.py --timeout 120  # 设置运行超时为120秒
        """
    )
    parser.add_argument('--no-run', action='store_true', 
                       help='编译成功后不运行程序（默认会自动运行）')
    parser.add_argument('--timeout', type=int, default=None, 
                       help='程序运行超时时间（秒），默认不限制（按Ctrl+C停止）')
    
    args = parser.parse_args()
    
    builder = QtBuilder()
    
    # 编译项目
    success, output, errors = builder.build()
    
    if success:
        print("\n" + "=" * 70)
        print("[OK] 编译成功！")
        print("=" * 70)
        builder.save_errors([])  # 清除之前的错误
        
        # 默认自动运行程序（除非指定了--no-run）
        if not args.no_run:
            run_success, run_output = builder.run(timeout=args.timeout)
            if not run_success:
                print(f"\n[WARN] 运行出现问题: {run_output}")
        else:
            print("\n提示: 已跳过运行程序（使用了 --no-run 参数）")
    else:
        print("\n" + "=" * 70)
        print("[X] 编译失败！")
        print("=" * 70)
        builder.save_errors(errors)
        
        print(f"\n[INFO] 下一步操作:")
        print("1. 查看错误详情:")
        print(f"   - 完整编译输出: {BUILD_LOG}")
        print(f"   - 错误信息JSON: {ERROR_LOG}")
        print("2. 将错误信息提供给Cursor AI进行修复:")
        print(f"   可以将 {ERROR_LOG} 的内容复制给AI")
        print("3. 或者直接说: '编译出错了，请修复'")
        sys.exit(1)


if __name__ == "__main__":
    main()

