#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <set>
#include <algorithm>
#include <unordered_set>

using json = nlohmann::ordered_json;

enum class Status { NONE, OK, DIFF, ERR };

static const char* sym(Status s){
    switch(s){
        case Status::OK:  return u8"√";
        case Status::DIFF:return u8"×";
        case Status::ERR: return u8"E";
        default:          return "";
    }
}

struct Row { std::string left, right; Status mark; };

// --------- 文本工具：换行到固定宽度，并保持对齐 ---------
static std::vector<std::string> wrap(const std::string& s, size_t w){
    if (w == 0) return {s};
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size(); ){
        size_t len = std::min(w, s.size() - i);
        out.push_back(s.substr(i, len));
        i += len;
    }
    if (out.empty()) out.push_back("");
    return out;
}

static void emit_padded(std::ostream& os,
                        const std::string& L,
                        const std::string& R,
                        Status st,
                        size_t colw,
                        size_t pad_between = 2)
{
    auto Lw = wrap(L, colw);
    auto Rw = wrap(R, colw);
    size_t lines = std::max(Lw.size(), Rw.size());
    for (size_t i = 0; i < lines; ++i){
        std::string l = (i < Lw.size()? Lw[i] : "");
        std::string r = (i < Rw.size()? Rw[i] : "");
        os << std::left << std::setw((int)colw) << l
           << std::string(pad_between, ' ')
           << std::left << std::setw((int)colw) << r
           << std::string(pad_between, ' ')
           << (i==0 ? sym(st) : "") << "\n";
    }
}

static std::string indent(int n){ return std::string(n, ' '); }

static std::string keylabel(const std::string& key){
    if (key.empty()) return "";
    if (!key.empty() && key.front()=='[') return key + ": ";
    return "\"" + key + "\": ";
}

static Status leaf_status(const json* L, const json* R){
    if (!L || !R) return Status::ERR;
    if (L->type() != R->type()) return Status::ERR;
    return (*L == *R) ? Status::OK : Status::DIFF;
}

// --------- 生成对齐行（先收集到 rows，再统一渲染） ---------
static void diff_collect(const json* L, const json* R,
                         int pad, const std::string& key,
                         std::vector<Row>& rows)
{
    auto mk = [&](const std::string& l, const std::string& r, Status s){
        rows.push_back({l, r, s});
    };

    // 某侧缺失
    if (!L && !R){
        mk(indent(pad) + keylabel(key) + "<missing>",
           indent(pad) + keylabel(key) + "<missing>", Status::ERR);
        return;
    }
    if (!L && R){
        // 展开右侧结构
        if (R->is_object()){
            mk(indent(pad) + keylabel(key) + "<missing>",
               indent(pad) + keylabel(key) + "{", Status::ERR);
            // 遍历右对象
            for (auto& [k, v] : R->items())
                diff_collect(nullptr, &v, pad+2, k, rows);
            mk(indent(pad) + "}", indent(pad) + "}", Status::NONE);
        } else if (R->is_array()){
            mk(indent(pad) + keylabel(key) + "<missing>",
               indent(pad) + keylabel(key) + "[", Status::ERR);
            for (size_t i=0;i<R->size();++i)
                diff_collect(nullptr, &(*R)[i], pad+2, "["+std::to_string(i)+"]", rows);
            mk(indent(pad) + "]", indent(pad) + "]", Status::NONE);
        } else {
            mk(indent(pad) + keylabel(key) + "<missing>",
               indent(pad) + keylabel(key) + R->dump(), Status::ERR);
        }
        return;
    }
    if (L && !R){
        // 展开左侧结构
        if (L->is_object()){
            mk(indent(pad) + keylabel(key) + "{",
               indent(pad) + keylabel(key) + "<missing>", Status::ERR);
            for (auto& [k, v] : L->items())
                diff_collect(&v, nullptr, pad+2, k, rows);
            mk(indent(pad) + "}", indent(pad) + "}", Status::NONE);
        } else if (L->is_array()){
            mk(indent(pad) + keylabel(key) + "[",
               indent(pad) + keylabel(key) + "<missing>", Status::ERR);
            for (size_t i=0;i<L->size();++i)
                diff_collect(&(*L)[i], nullptr, pad+2, "["+std::to_string(i)+"]", rows);
            mk(indent(pad) + "]", indent(pad) + "]", Status::NONE);
        } else {
            mk(indent(pad) + keylabel(key) + L->dump(),
               indent(pad) + keylabel(key) + "<missing>", Status::ERR);
        }
        return;
    }

    // 两侧都有
    const json& A = *L;
    const json& B = *R;

    if (A.type() != B.type()){
        // 类型不一致：左按结构展开，右作为摘要（或相反）
        if (A.is_object()){
            // 打开大括号（左右各一行）
            mk(indent(pad) + keylabel(key) + "{",
            indent(pad) + keylabel(key) + "{", Status::NONE);

            // 先按左侧(ours)的原始顺序遍历
            std::unordered_set<std::string> seen;
            seen.reserve(A.size() * 2);

            for (auto& [k, va] : A.items()) {
                const json* rb = B.contains(k) ? &B.at(k) : nullptr;
                diff_collect(&va, rb, pad+2, k, rows);
                seen.insert(k);
            }

            // 再把右侧(golden)独有的键，按右侧自己的顺序补上
            for (auto& [k, vb] : B.items()) {
                if (!seen.count(k)) {
                    diff_collect(nullptr, &vb, pad+2, k, rows);
                }
            }

            // 关闭大括号
            mk(indent(pad) + "}", indent(pad) + "}", Status::NONE);
            return;
        }else if (A.is_array()){
            mk(indent(pad) + keylabel(key) + "[",
               indent(pad) + keylabel(key) + std::string("<") + B.type_name() + ">", Status::ERR);
            for (size_t i=0;i<A.size();++i)
                diff_collect(&A[i], nullptr, pad+2, "["+std::to_string(i)+"]", rows);
            mk(indent(pad) + "]", indent(pad) + "]", Status::NONE);
        } else {
            mk(indent(pad) + keylabel(key) + A.dump(),
               indent(pad) + keylabel(key) + std::string("<") + B.type_name() + ">", Status::ERR);
        }
        return;
    }

    // 同类型
    if (A.is_primitive()){
        Status st = leaf_status(&A, &B);
        mk(indent(pad) + keylabel(key) + A.dump(),
           indent(pad) + keylabel(key) + B.dump(), st);
        return;
    }

    if (A.is_array()){
        Status hdr = (A.size()==B.size()? Status::NONE : Status::ERR);
        mk(indent(pad) + keylabel(key) + "[",
           indent(pad) + keylabel(key) + "[", hdr);
        size_t n = std::max(A.size(), B.size());
        for (size_t i=0;i<n;++i){
            const json* a = (i<A.size()? &A[i] : nullptr);
            const json* b = (i<B.size()? &B[i] : nullptr);
            diff_collect(a, b, pad+2, "["+std::to_string(i)+"]", rows);
        }
        mk(indent(pad) + "]", indent(pad) + "]", Status::NONE);
        return;
    }
    
    if (A.is_object()){
        mk(indent(pad) + keylabel(key) + "{",
        indent(pad) + keylabel(key) + "{", Status::NONE);

        // 先按左侧(ours)原始顺序
        std::unordered_set<std::string> seen;
        seen.reserve(A.size() * 2);

        for (auto& [k, va] : A.items()) {
            const json* rb = B.contains(k) ? &B.at(k) : nullptr;
            diff_collect(&va, rb, pad+2, k, rows);
            seen.insert(k);
        }
        // 再补右侧(golden)独有键，按右侧自己的原始顺序
        for (auto& [k, vb] : B.items()) {
            if (!seen.count(k)) {
                diff_collect(nullptr, &vb, pad+2, k, rows);
            }
        }

        mk(indent(pad) + "}", indent(pad) + "}", Status::NONE);
        return;
    }
}

// --------- 主程序：渲染为左右两栏对齐文本 ---------
int main(int argc, char** argv){
    // 输入输出
    std::string left_path  = (argc >= 2 ? argv[1] : "file1.json");
    std::string right_path = (argc >= 3 ? argv[2] : "file2.json");
    std::string out_path   = (argc >= 4 ? argv[3] : "report.txt");

    json L, R;
    try {
        std::ifstream fl(left_path), fr(right_path);
        if (!fl || !fr){ std::cerr << "无法打开输入文件\n"; return 2; }
        fl >> L; fr >> R;
    } catch (const std::exception& e){
        std::cerr << "解析失败: " << e.what() << "\n"; return 2;
    }

    std::vector<Row> rows;
    diff_collect(&L, &R, 0, "", rows);

    std::ofstream ofs(out_path);
    if (!ofs){ std::cerr << "无法写入 " << out_path << "\n"; return 2; }

    // 两栏宽度（可按需要调整）
    const size_t COLW = 56;
    ofs << std::left << std::setw((int)COLW) << "OURS (Left)"
        << "  " << std::left << std::setw((int)COLW) << "GOLDEN (Right)"
        << "  " << "RESULT\n";
    ofs << std::string(COLW*2 + 6, '-') << "\n";

    for (auto& r : rows){
        emit_padded(ofs, r.left, r.right, r.mark, COLW, 2);
    }

    std::cout << "已生成报告: " << out_path << "\n";
    return 0;
}
