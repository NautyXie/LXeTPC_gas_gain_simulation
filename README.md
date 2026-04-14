# LXeTPC Gas Gain / Electroluminescence Simulation

## 1) 项目简介 | Project Summary

本项目用于模拟 LXeTPC 中电子从液氙 (LXe) 漂移到液面、再进入气氙 (GXe) 产生电致发光 (EL) 的全过程。流程由三部分组成：

1. COMSOL 参数化扫描生成网格与电场输入。
2. Garfield++ 在给定场图下模拟电子输运与碰撞过程。
3. Jupyter Notebook (Python) 对轨迹与光子统计进行分析。

This project simulates the full EL workflow in a LXeTPC:

1. COMSOL parameter scans generate mesh and electric field maps.
2. Garfield++ simulates electron transport/collisions with those maps.
3. Jupyter/Python notebooks perform statistical analysis on trajectories and EL observables.

---

## 2) 当前仿真链路 | Current Simulation Chain

### Step A: 输入场图 | Input field maps

- Mesh: `input/mesh/mesh_hL_<height>.mphtxt`
- Field: `input/field/field_hL_<height>.txt`
- Dielectrics: `input/dielectrics_l.dat`, `input/dielectrics_g.dat`

### Step B: Garfield++ 仿真 | Garfield++ transport

- 程序入口: `main.cpp`
- 物理流程实现: `include/gassim.hh`
- 每个高度点会进行若干事件模拟，分别输出：
	- `output/LXe_track/track_<height>_<event>.dat`
	- `output/GXe_track/track_<height>_<event>.dat`

### Step C: 统计分析 | Statistical analysis

- Notebook: `analysis1.ipynb`, `analysis2.ipynb`
- 指标包括：液面到达位置分布、EL 光子数分布、时间分布等。

---

## 3) 快速开始 | Quick Start

### 3.1 构建 | Build

```bash
cmake -S . -B build
cmake --build build -j
```

### 3.2 运行前检查 | Preflight check

```bash
python run.py --check-only
```

### 3.3 小规模试跑 | Small test run

```bash
python run.py \
	--height-min 0 --height-max 0 --height-step 1 \
	--events 1000 --max-workers 1
```

### 3.4 全扫描运行 | Full scan

```bash
python run.py --height-min -10 --height-max 50 --height-step 1
```

运行摘要会写入 `logs/run_summary_<timestamp>.json`。

---

## 4) 目录总览 | Directory Overview

```text
.
├── main.cpp                     # C++ entry
├── include/gassim.hh            # Garfield++ simulation logic
├── run.py                       # Scheduler and batch launcher
├── input/                       # COMSOL-exported mesh/field + dielectric files
├── analysis1.ipynb              # Early analysis notebook
├── analysis2.ipynb              # Main analysis notebook
├── ComsolMultiphysicsFile/      # COMSOL .mph sources
├── docs/                        # Detailed bilingual documentation
└── build/                       # CMake build artifacts
```

---

## 5) 详细文档 | Detailed Docs

- `docs/01_architecture_cn_en.md`: 架构与执行流程
- `docs/02_data_contract_cn_en.md`: 输入输出数据契约
- `docs/03_scheduler_usage_cn_en.md`: 调度脚本与运行策略
- `docs/04_analysis_workflow_cn_en.md`: Notebook 分析流程
- `docs/05_directory_and_migration_cn_en.md`: 目录规范与迁移建议
- `docs/06_validation_checklist_cn_en.md`: 验证与排查清单

---

## 6) 本轮已完成更新 | Updates in this iteration

1. 重构 `run.py`：支持可配置并发、预检查、失败重试、JSON 摘要。
2. 改进 `main.cpp`：支持事件数与输出根目录参数，自动创建输出目录。
3. 修正 `CMakeLists.txt`：设置 C++17，修正 ALGLIB 源文件路径。

---

## 7) 下一步计划 | Next Steps

1. 输出格式升级为 HDF5，并定义统一 schema。
2. Notebook 读取统一到新数据接口。
3. 清理重复输入目录并引入 manifest 完整性检查。
