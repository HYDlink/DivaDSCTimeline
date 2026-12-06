#!/usr/bin/env python3
"""从 ReDIVA（MIT，korenkonder）源码生成 FT DSC opcode 表与参数语义表。

用法：python tools/gen_opcode_table.py <ReDIVA 根目录> <输出 .inc 路径>

- 指令名与参数个数：src/KKdLib/dsc.cpp 的 dsc_ac_func[] 前 107 项（FT）。
- 参数语义：src/ReDIVA/pv_game/pv_game_pv_data.cpp 中 pv_game_pv_data::dsc_ctrl 的逐 opcode switch。
  只提取“变量名 = data[k]”与“×0.001”缩放；提取不到的参数在界面上只显示原始值。
- 少量手工补充见 OVERRIDES，每条都注明出处。
生成结果检入仓库；ReDIVA 更新后重新运行本脚本。
"""
import re
import sys
from pathlib import Path

# 手工补充：键为 opcode 名，值为 {参数序号: (名称, 缩放)}；覆盖或补全自动提取结果。
OVERRIDES = {
    # 执行器里三个分量都赋给 pos，按 x/y/z 顺序命名（pv_game_pv_data.cpp MIKU_MOVE）。
    'MIKU_MOVE': {1: ('pos_x', 0.001), 2: ('pos_y', 0.001), 3: ('pos_z', 0.001)},
    # TARGET 在执行器外处理；7 参数布局取自 src/KKdLib/dsc.hpp 的 dsc_note7。
    'TARGET': {0: ('type', 1.0), 1: ('pos_x', 1.0), 2: ('pos_y', 1.0), 3: ('angle', 1.0),
               4: ('distance', 1.0), 5: ('amplitude', 1.0), 6: ('frequency', 1.0)},
    # BAR_TIME_SET 执行器中 time_signature = data[1] + 1，即每小节拍数减一。
    'BAR_TIME_SET': {0: ('bpm', 1.0), 1: ('beats_per_bar_minus_1', 1.0)},
    # TIME 单位为 10 微秒（dsc_time = 10000LL * data[0]，curr_time 为纳秒）。
    'TIME': {0: ('time_10us', 1.0)},
}


def load_table(reddiva: Path):
    src = (reddiva / 'src/KKdLib/dsc.cpp').read_text(encoding='utf-8-sig').replace('\r\n', '\n')
    block = re.search(r'dsc_ac_func\[\] = \{(.*?)\};', src, re.S).group(1)
    rows = re.findall(r'\{\s*(\d+),\s*(\d+),\s*(\d+),\s*u8"(\w+)"\s*\}', block)
    count = int(re.search(r'#define DSC_FT_FUNC_COUNT (\d+)', src).group(1))
    table = [(int(a), int(b), int(c), n) for a, b, c, n in rows][:count]
    assert [r[0] for r in table] == list(range(count)), 'FT 表编号不连续'
    return table


def load_cases(reddiva: Path):
    s = (reddiva / 'src/ReDIVA/pv_game/pv_game_pv_data.cpp').read_text(encoding='utf-8-sig').replace('\r\n', '\n')
    start = s.index('    switch (func) {\n    case DSC_FT_END')
    body = s[start:]
    parts = re.split(r'\n    case (DSC_FT_\w+): \{', body)
    cases = {}
    for i in range(1, len(parts), 2):
        txt = parts[i + 1]
        stop = txt.find('\n    } break;')
        cases[parts[i][7:]] = txt[:stop] if stop >= 0 else ''
    # 贯穿标签：case A:\n case B:\n case C: { ... } 共用 C 的实现。
    for labels, b in re.findall(r'((?:\n    case DSC_FT_\w+:)+)\n    case DSC_FT_(\w+): \{', body):
        for a in re.findall(r'DSC_FT_(\w+):', labels):
            cases[a] = cases.get(b, '')
    return cases


def extract(code: str):
    params = {}
    rob_first = False
    for line in code.split('\n'):
        t = line.strip()
        m = re.match(r'rob_id = \(ROB_ID\)data\[(\d+)\];', t)
        if m:
            params.setdefault(int(m.group(1)), ('rob_id', 1.0))
            rob_first = rob_first or m.group(1) == '0'
            continue
        m = re.match(r'(?:int32_t|float_t|bool|uint32_t|color4u8|int64_t)\s+(\w+)\s*=\s*(.*?);', t)
        if m and 'data[' in m.group(2):
            k = re.search(r'data\[(\d+)\]', m.group(2))
            if not k:
                continue
            k = int(k.group(1))
            name, expr = m.group(1), m.group(2)
            scale = 0.001 if '0.001f' in expr else 1.0
            if name.endswith('_int') and re.search(r'\(float_t\)' + name + r' \* 0\.001f', code):
                scale = 0.001
            name = re.sub(r'_int$', '', name)
            params.setdefault(k, (name, scale))
            continue
        m = re.match(r'([\w\.\[\]]+)\s*=\s*\(float_t\)data\[(\d+)\]\s*\*\s*0\.001f;', t)
        if m:
            name = m.group(1).replace('[', '').replace(']', '').replace('.', '_')
            params.setdefault(int(m.group(2)), (name, 0.001))
    return params, rob_first


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    reddiva, out = Path(sys.argv[1]), Path(sys.argv[2])
    table = load_table(reddiva)
    cases = load_cases(reddiva)
    lines = [
        '// 自动生成，请勿手改：tools/gen_opcode_table.py',
        '// 来源：ReDIVA（MIT License, Copyright (c) 2024 korenkonder）',
        '//   src/KKdLib/dsc.cpp dsc_ac_func[]（FT 指令名与参数个数）',
        '//   src/ReDIVA/pv_game/pv_game_pv_data.cpp pv_game_pv_data::dsc_ctrl（参数语义）',
        '// 语义状态：Implemented=执行器有实现；EmptyBranch=执行器为空分支；NotHandled=执行器未处理。',
        '',
    ]
    entries = []
    for op, length_old, length, name in table:
        code = cases.get(name)
        if code is None:
            status, params, rob = 'NotHandled', {}, False
        elif not code.strip():
            status, params, rob = 'EmptyBranch', {}, False
        else:
            status = 'Implemented'
            params, rob = extract(code)
        if name in ('END', 'PV_END') and status == 'EmptyBranch':
            status = 'Implemented'  # 由 dsc_ctrl 外层流程处理，无参数。
        params = dict(params)
        params.update(OVERRIDES.get(name, {}))
        params = {k: v for k, v in params.items() if k < max(length, length_old)}
        if params:
            arr = ', '.join('{%d, "%s", %sf}' % (k, n, repr(float(sc))) for k, (n, sc) in sorted(params.items()))
            lines.append('static const ParamInfo kParams_%s[] = {%s};' % (name, arr))
            ref = 'kParams_%s, %d' % (name, len(params))
        else:
            ref = 'nullptr, 0'
        entries.append('    {%d, %d, %d, "%s", SemanticStatus::%s, %s, %s},' % (
            op, length_old, length, name, status, 'true' if rob else 'false', ref))
    lines.append('')
    lines.append('static const OpcodeInfo kFtOpcodes[kFtOpcodeCount] = {')
    lines.extend(entries)
    lines.append('};')
    out.write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print('已生成 %d 个 opcode -> %s' % (len(entries), out))
    return 0


if __name__ == '__main__':
    sys.exit(main())
