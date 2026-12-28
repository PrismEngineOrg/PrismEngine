#include "prism/anim/pac.hpp"
#include <fstream>

namespace prism::anim {

namespace {

Result<Value> ReadValue(core::BinaryReader& r) {
    auto tag = r.ReadU8();
    if (!tag) return std::unexpected(tag.error());
    switch (static_cast<ValueType>(*tag)) {
        case ValueType::Null: return Value{std::monostate{}};
        case ValueType::Bool: {
            auto b = r.ReadU8();
            if (!b) return std::unexpected(b.error());
            return Value{*b != 0};
        }
        case ValueType::Int: {
            auto v = r.ReadI64();
            if (!v) return std::unexpected(v.error());
            return Value{*v};
        }
        case ValueType::Float: {
            auto v = r.ReadF64();
            if (!v) return std::unexpected(v.error());
            return Value{*v};
        }
        case ValueType::Vec2: {
            auto x = r.ReadF32(); if (!x) return std::unexpected(x.error());
            auto y = r.ReadF32(); if (!y) return std::unexpected(y.error());
            return Value{Vec2{*x, *y}};
        }
        case ValueType::Vec3: {
            auto x = r.ReadF32(); if (!x) return std::unexpected(x.error());
            auto y = r.ReadF32(); if (!y) return std::unexpected(y.error());
            auto z = r.ReadF32(); if (!z) return std::unexpected(z.error());
            return Value{Vec3{*x, *y, *z}};
        }
        case ValueType::Quat: {
            auto x = r.ReadF32(); if (!x) return std::unexpected(x.error());
            auto y = r.ReadF32(); if (!y) return std::unexpected(y.error());
            auto z = r.ReadF32(); if (!z) return std::unexpected(z.error());
            auto w = r.ReadF32(); if (!w) return std::unexpected(w.error());
            return Value{Quat{*x, *y, *z, *w}};
        }
        case ValueType::StringId: {
            auto idx = r.ReadU32();
            if (!idx) return std::unexpected(idx.error());
            return Value{StringId{*idx}};
        }
    }
    return std::unexpected(Error{"Invalid ValueType tag in .pac"});
}

Result<CompiledAnim> DeserializeAnim(std::span<const std::byte> bytes) {
    core::BinaryReader r(bytes);
    CompiledAnim anim;

    auto name = r.ReadString(); if (!name) return std::unexpected(name.error());
    anim.name = std::string(*name);

    auto fps = r.ReadU32(); if (!fps) return std::unexpected(fps.error());
    anim.fps = *fps;

    auto paramCount = r.ReadU32(); if (!paramCount) return std::unexpected(paramCount.error());
    anim.paramTypes.reserve(*paramCount);
    for (uint32_t i = 0; i < *paramCount; ++i) {
        auto pt = r.ReadU16(); if (!pt) return std::unexpected(pt.error());
        anim.paramTypes.push_back(static_cast<TypeId>(*pt));
    }

    auto strCount = r.ReadU32(); if (!strCount) return std::unexpected(strCount.error());
    anim.stringTable.reserve(*strCount);
    for (uint32_t i = 0; i < *strCount; ++i) {
        auto s = r.ReadString(); if (!s) return std::unexpected(s.error());
        anim.stringTable.emplace_back(*s);
    }

    auto instrCount = r.ReadU32(); if (!instrCount) return std::unexpected(instrCount.error());
    anim.instructions.reserve(*instrCount);
    for (uint32_t i = 0; i < *instrCount; ++i) {
        Instruction instr;
        auto op = r.ReadU8(); if (!op) return std::unexpected(op.error());
        auto flags = r.ReadU8(); if (!flags) return std::unexpected(flags.error());
        auto slot = r.ReadU16(); if (!slot) return std::unexpected(slot.error());
        auto pot = r.ReadU16(); if (!pot) return std::unexpected(pot.error());
        auto easing = r.ReadU16(); if (!easing) return std::unexpected(easing.error());
        auto strIdx = r.ReadU32(); if (!strIdx) return std::unexpected(strIdx.error());
        auto auxIdx = r.ReadU32(); if (!auxIdx) return std::unexpected(auxIdx.error());
        auto dur = r.ReadF32(); if (!dur) return std::unexpected(dur.error());
        auto fromV = ReadValue(r); if (!fromV) return std::unexpected(fromV.error());
        auto toV = ReadValue(r); if (!toV) return std::unexpected(toV.error());

        instr.op = static_cast<Opcode>(*op);
        instr.flags = *flags;
        instr.slot = *slot;
        instr.propOrType = *pot;
        instr.easing = *easing;
        instr.strIndex = *strIdx;
        instr.auxIndex = *auxIdx;
        instr.durationSec = *dur;
        instr.fromValue = *fromV;
        instr.toValue = *toV;
        anim.instructions.push_back(std::move(instr));
    }
    return anim;
}

std::vector<std::string_view> SplitPathView(std::string_view path) {
    std::vector<std::string_view> parts;
    size_t start = 0;
    while (start < path.size()) {
        size_t end = path.find_first_of("./", start);
        if (end == std::string_view::npos) {
            if (start < path.size()) parts.push_back(path.substr(start));
            break;
        }
        if (end > start) parts.push_back(path.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

} // namespace

Result<PacBundle> PacBundle::OpenMemory(std::span<const std::byte> data) {
    if (data.size() < 16) {
        return std::unexpected(Error{"Buffer too small to be a .pac bundle"});
    }
    core::BinaryReader r(data);
    auto magic = r.ReadU32(); if (!magic) return std::unexpected(magic.error());
    if (*magic != kPacMagic) return std::unexpected(Error{"Invalid .pac magic"});

    auto version = r.ReadU16(); if (!version) return std::unexpected(version.error());
    if (*version != kPacVersion) return std::unexpected(Error{"Unsupported .pac version"});

    auto flags = r.ReadU16(); if (!flags) return std::unexpected(flags.error());
    (void)flags;
    auto entryCountHdr = r.ReadU32(); if (!entryCountHdr) return std::unexpected(entryCountHdr.error());
    (void)entryCountHdr;
    auto expectedCrc = r.ReadU32(); if (!expectedCrc) return std::unexpected(expectedCrc.error());

    uint32_t actualCrc = core::Crc32(data.subspan(16));
    if (actualCrc != *expectedCrc) {
        return std::unexpected(Error{".pac CRC32 mismatch"});
    }

    PacBundle bundle;
    bundle.data_ = data;

    auto dirCount = r.ReadU32(); if (!dirCount) return std::unexpected(dirCount.error());
    bundle.dirs_.resize(*dirCount);
    for (uint32_t i = 0; i < *dirCount; ++i) {
        auto parentIdx = r.ReadU32(); if (!parentIdx) return std::unexpected(parentIdx.error());
        auto name = r.ReadString(); if (!name) return std::unexpected(name.error());
        auto childCount = r.ReadU32(); if (!childCount) return std::unexpected(childCount.error());
        bundle.dirs_[i].parentIndex = *parentIdx;
        bundle.dirs_[i].name = std::string(*name);
        bundle.dirs_[i].childDirs.reserve(*childCount);
        for (uint32_t c = 0; c < *childCount; ++c) {
            auto cid = r.ReadU32(); if (!cid) return std::unexpected(cid.error());
            bundle.dirs_[i].childDirs.push_back(*cid);
        }
        auto entCount = r.ReadU32(); if (!entCount) return std::unexpected(entCount.error());
        bundle.dirs_[i].entries.reserve(*entCount);
        for (uint32_t e = 0; e < *entCount; ++e) {
            auto eid = r.ReadU32(); if (!eid) return std::unexpected(eid.error());
            bundle.dirs_[i].entries.push_back(*eid);
        }
    }

    auto entryCount = r.ReadU32(); if (!entryCount) return std::unexpected(entryCount.error());
    bundle.entries_.resize(*entryCount);
    for (uint32_t i = 0; i < *entryCount; ++i) {
        auto parentIdx = r.ReadU32(); if (!parentIdx) return std::unexpected(parentIdx.error());
        auto name = r.ReadString(); if (!name) return std::unexpected(name.error());
        auto codec = r.ReadU8(); if (!codec) return std::unexpected(codec.error());
        auto uncomp = r.ReadU32(); if (!uncomp) return std::unexpected(uncomp.error());
        auto comp = r.ReadU32(); if (!comp) return std::unexpected(comp.error());
        auto offset = r.ReadU32(); if (!offset) return std::unexpected(offset.error());

        bundle.entries_[i] = {
            *parentIdx,
            std::string(*name),
            static_cast<core::CompressionCodec>(*codec),
            *uncomp,
            *comp,
            *offset
        };
    }

    return bundle;
}

Result<PacBundle> PacBundle::OpenFile(std::string_view filePath) {
    std::ifstream ifs{std::string(filePath), std::ios::binary | std::ios::ate};
    if (!ifs) {
        return std::unexpected(Error{"Failed to open .pac file: " + std::string(filePath)});
    }
    auto size = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<std::byte> storage(static_cast<size_t>(size));
    if (!ifs.read(reinterpret_cast<char*>(storage.data()), size)) {
        return std::unexpected(Error{"Failed to read .pac file: " + std::string(filePath)});
    }
    auto res = OpenMemory(storage);
    if (!res) return std::unexpected(res.error());
    res->ownedStorage_ = std::move(storage);
    res->data_ = res->ownedStorage_;
    return res;
}

Result<CompiledAnim> PacBundle::Resolve(std::string_view path) const {
    if (dirs_.empty()) {
        return std::unexpected(Error{"Empty .pac bundle"});
    }
    auto parts = SplitPathView(path);
    if (parts.empty()) {
        return std::unexpected(Error{"Empty path"});
    }

    uint32_t curDir = 0;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        bool found = false;
        for (uint32_t childIdx : dirs_[curDir].childDirs) {
            if (dirs_[childIdx].name == parts[i]) {
                curDir = childIdx;
                found = true;
                break;
            }
        }
        if (!found) {
            return std::unexpected(Error{"Directory not found in .pac: " + std::string(parts[i])});
        }
    }

    std::string_view targetName = parts.back();
    for (uint32_t entryIdx : dirs_[curDir].entries) {
        const auto& rec = entries_[entryIdx];
        if (rec.name == targetName) {
            if (rec.dataOffset + rec.compressedSize > data_.size()) {
                return std::unexpected(Error{".pac entry payload out of bounds"});
            }
            auto payload = data_.subspan(rec.dataOffset, rec.compressedSize);
            auto decompressed = core::Decompress(payload, rec.uncompressedSize, rec.codec);
            if (!decompressed) return std::unexpected(decompressed.error());
            return DeserializeAnim(*decompressed);
        }
    }

    return std::unexpected(Error{"Animation not found in .pac: " + std::string(path)});
}

} // namespace prism::anim
