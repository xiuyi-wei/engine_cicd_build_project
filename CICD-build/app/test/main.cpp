#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <string>
#include <set>
#include <algorithm>

using json = nlohmann::json;

static std::string indent(int n){ return std::string(n, ' '); }

static void print_value(std::ostream& os, const json& v){
    os << v.dump(); // 让 nlohmann 来处理字符串转义/数值/布尔/null
}

enum class Status { OK, DIFF, ERR };

// 比较两个叶子值：相同→OK，类型不同/任一缺失→ERR，类型相同但值不同→DIFF
static Status leaf_status(const json* L, const json* R){
    if (!L || !R) return Status::ERR;
    if (L->type() != R->type()) return Status::ERR;
    return (*L == *R) ? Status::OK : Status::DIFF;
}

static const char* sym(Status s){
    switch(s){
        case Status::OK:  return u8"√";
        case Status::DIFF:return u8"×";
        default:          return u8"E";
    }
}

// 递归打印（按“我们的结果”结构为主），行尾追加： // golden: ...  [√/×/E]
static void dump_compare(const json& L, const json& R, std::ostream& os, int pad, const std::string& key="") {
    const bool hasKey = !key.empty();

    auto print_kv_prefix = [&](char open){
        if (hasKey) os << indent(pad) << "\"" << key << "\": " << open << "\n";
        else        os << indent(pad) << open << "\n";
    };

    // 类型不一致（对象 vs 数组 vs 标量）：整块标 E，并完整打印双方摘要
    if (L.type() != R.type()){
        if (L.is_object()){
            os << indent(pad) << (hasKey? ("\""+key+"\": ") : "") << "{ // TYPE_MISMATCH golden: " << R.type_name() << " " << sym(Status::ERR) << "\n";
            // 仍递归打印我方对象的成员（右侧只在每行尾展示 golden 值）
            std::set<std::string> keysL, keysR;
            for (auto& [k,_] : L.items()) keysL.insert(k);
            for (auto& [k,_] : R.items()) keysR.insert(k);
            for (auto& k : keysL){
                const json* r = R.contains(k) ? &R.at(k) : nullptr;
                dump_compare(L.at(k), r? *r : json(), os, pad+2, k);
            }
            // 打印仅 golden 有的键（我们缺失）
            for (auto& k : keysR){
                if (!L.contains(k)){
                    os << indent(pad+2) << "\"" << k << "\": <missing> // golden: " << R.at(k).dump() << " " << sym(Status::ERR) << "\n";
                }
            }
            os << indent(pad) << "}\n";
            return;
        }
        if (L.is_array()){
            os << indent(pad) << (hasKey? ("\""+key+"\": ") : "") << "[ // TYPE_MISMATCH golden: " << R.type_name() << " " << sym(Status::ERR) << "\n";
            for (size_t i=0;i<L.size();++i){
                const json* r = R.is_array() && i<R.size()? &R[i] : nullptr;
                dump_compare(L[i], r? *r : json(), os, pad+2);
            }
            os << indent(pad) << "]\n";
            return;
        }
        // 我方是标量，右边是对象/数组
        os << indent(pad);
        if (hasKey) os << "\"" << key << "\": ";
        print_value(os, L);
        os << " // golden: " << R.type_name() << " " << sym(Status::ERR) << "\n";
        return;
    }

    // 同类型
    if (L.is_primitive()){
        // 叶子：直接对比
        Status st = leaf_status(&L, &R);
        os << indent(pad);
        if (hasKey) os << "\"" << key << "\": ";
        print_value(os, L);
        os << " // golden: " << R.dump() << " " << sym(st) << "\n";
        return;
    }

    if (L.is_array()){
        // 数组头，若长度不同，在头行就标 E
        Status st = (L.size()==R.size()? Status::OK : Status::ERR);
        os << indent(pad);
        if (hasKey) os << "\"" << key << "\": ";
        os << "[";
        if (st==Status::ERR) os << " // LEN " << L.size() << " vs " << R.size() << " " << sym(st);
        os << "\n";
        size_t n = std::max(L.size(), R.size());
        for (size_t i=0;i<n;++i){
            const json* l = (i<L.size()? &L[i] : nullptr);
            const json* r = (i<R.size()? &R[i] : nullptr);
            if (l && r){
                dump_compare(*l, *r, os, pad+2);
            }else if (l && !r){
                os << indent(pad+2);
                print_value(os, *l);
                os << " // golden: <missing> " << sym(Status::ERR) << "\n";
            }else{ // !l && r
                os << indent(pad+2) << "<missing> // golden: " << r->dump() << " " << sym(Status::ERR) << "\n";
            }
        }
        os << indent(pad) << "]\n";
        return;
    }

    if (L.is_object()){
        os << indent(pad);
        if (hasKey) os << "\"" << key << "\": ";
        os << "{\n";

        // 先打印我们有的键（按字典序，保持稳定）
        std::set<std::string> keysL, keysR;
        for (auto& [k,_] : L.items()) keysL.insert(k);
        for (auto& [k,_] : R.items()) keysR.insert(k);

        for (auto& k : keysL){
            const json* r = R.contains(k) ? &R.at(k) : nullptr;
            if (r) dump_compare(L.at(k), *r, os, pad+2, k);
            else{
                os << indent(pad+2) << "\"" << k << "\": ";
                print_value(os, L.at(k));
                os << " // golden: <missing> " << sym(Status::ERR) << "\n";
            }
        }
        // 再补充 golden 独有的键
        for (auto& k : keysR){
            if (!L.contains(k)){
                os << indent(pad+2) << "\"" << k << "\": <missing> // golden: " << R.at(k).dump() << " " << sym(Status::ERR) << "\n";
            }
        }

        os << indent(pad) << "}\n";
        return;
    }
}

int main(int argc, char** argv){
    // if (argc < 4){
    //     std::cerr << "用法: " << argv[0] << " <ours.json> <golden.json> <report.txt>\n";
    //     return 2;
    // }
    
    std::string ours_path = "file1.json";
    std::string golden_path = "file2.json";
    std::string out_path = "report.txt";

    json L, R;
    try{
        std::ifstream fl(ours_path), fr(golden_path);
        if(!fl || !fr){ std::cerr << "打开文件失败\n"; return 2; }
        fl >> L; fr >> R;
    }catch(const std::exception& e){
        std::cerr << "解析失败: " << e.what() << "\n"; return 2;
    }

    std::ofstream ofs(out_path);
    if(!ofs){ std::cerr << "无法写入: " << out_path << "\n"; return 2; }

    ofs << "对照报告（左=ours，右=golden；叶子行尾只显示 √/×/E）\n";
    ofs << "说明：√=相同，×=同类型但值不同，E=结构/类型/缺失错误\n\n";
    dump_compare(L, R, ofs, 0);

    std::cout << "已生成报告: " << out_path << "\n";
    return 0;
}
