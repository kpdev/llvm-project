#include "PPTable.h"
#include "Config.h"
#include "InputFiles.h"
#include "InputSection.h"
#include "OutputSections.h"
#include "Relocations.h"
#include "SymbolTable.h"
#include "SyntheticSections.h"
#include "Symbols.h"
#include "Target.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Casting.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>

using namespace llvm;
using namespace llvm::ELF;
using namespace lld;
using namespace lld::elf;
using namespace llvm::object;

namespace {

struct PPInputs {
  SetVector<const InputSectionBase *> descSections;
  DenseMap<StringRef, uint64_t> sizeBySpecName;
  DenseMap<StringRef, std::vector<const InputSectionBase *>> sectionsBySpecName;
  DenseMap<StringRef, std::vector<const InputSectionBase *>> impls;
};

} // namespace

static constexpr StringLiteral descPrefix = "pp_desc_";
static constexpr StringLiteral specsPrefix = "pp_specs_";
static constexpr StringLiteral implPrefix = "pp_impl_";
static constexpr StringLiteral tablePrefix = "pp_table_";
static constexpr StringLiteral startSpecsPrefix = "__start_pp_specs_";
static constexpr StringLiteral markerPrefix = "__pp_marker_";
static constexpr StringLiteral tagValuePrefix = "__pp_tagval_";

static void printHandlerSrc(ELFSyncStream &s, const PPSymRef &handler);

// A pp_specs_<Gen> record is { name, create_spec }.
static uint64_t specRecordSize(const Ctx &ctx) { return 2 * ctx.arg.wordsize; }

// Calls fn(suffix, marker) for every __pp_marker_<suffix> defined in sec
template <class Fn>
static void forEachMarker(const InputSectionBase *sec, Fn fn) {
  for (Symbol *sym : sec->file->getSymbols()) {
    auto *d = dyn_cast_or_null<Defined>(sym);
    if (!d || d->section != sec)
      continue;
    StringRef name = d->getName();
    if (name.consume_front(markerPrefix))
      fn(name, *d);
  }
}

PPTableSection::PPTableSection(Ctx &ctx, StringRef fnName, PPDesc desc,
                               std::vector<PPImplRecord> records)
    : SyntheticSection(ctx, ctx.saver.save("pp_table_" + fnName),
                       (ctx.arg.isPic && ctx.arg.emachine == EM_X86_64)
                           ? SHT_NOBITS
                           : SHT_PROGBITS,
                       ctx.arg.isPic ? SHF_ALLOC | SHF_WRITE : SHF_ALLOC,
                       ctx.arg.wordsize),
      desc(std::move(desc)), records(std::move(records)) {}

size_t PPTableSection::getSize() const {
  return desc.tableSize * ctx.arg.wordsize;
}

bool PPTableSection::isNeeded() const { return !desc.specsStartNames.empty(); }

// PIC table cells are initialized by the dynamic loader. Queue their
// relocations only after LLD has computed symbol preemptibility, but before
// the dynamic relocation sections are finalized.
void PPTableSection::finalizeRelocations() {
  if (!ctx.arg.isPic || !isNeeded())
    return;
  if (ctx.arg.emachine != EM_X86_64) {
    Err(ctx) << name
             << ": PIC dispatch tables are currently supported only on x86-64";
    return;
  }
  if (!ctx.mainPart->relaDyn) {
    Err(ctx) << name << ": missing .rela.dyn for position-independent output";
    return;
  }

  std::vector<std::vector<StringRef>> specNames(desc.specsNames.size());
  for (size_t axis = 0; axis < desc.specsNames.size(); ++axis)
    for (const PPSpecNames &specs : desc.specsNames[axis])
      specNames[axis].insert(specNames[axis].end(), specs.names.begin(),
                             specs.names.end());

  std::vector<const PPImplRecord *> cellOwner(desc.tableSize, nullptr);
  auto addCellRelocation = [&](uint64_t index, const PPSymRef &handler) {
    uint64_t offset = index * ctx.arg.wordsize;
    if (handler.sym->isGnuIFunc()) {
      // With -z ifunc-noplt, a non-preemptible IFUNC remains an IFUNC
      // symbol after postScanRelocations. Let the dynamic loader invoke its
      // resolver through a symbol-based relocation.
      handler.sym->isExported = true;
      ctx.mainPart->relaDyn->addSymbolReloc(
          ctx.target->symbolicRel, *this, offset, *handler.sym,
          handler.addend);
    } else if (handler.sym->isPreemptible) {
      // Preserve ELF symbol lookup and interposition for default-visible
      // handlers.
      ctx.mainPart->relaDyn->addSymbolReloc(
          ctx.target->symbolicRel, *this, offset, *handler.sym,
          handler.addend);
    } else {
      // A locally bound handler can be fixed up by adding the DSO load bias.
      ctx.mainPart->relaDyn->addRelativeReloc(
          ctx.target->relativeRel, *this, offset, *handler.sym,
          handler.addend, ctx.target->symbolicRel, R_ABS);
    }
  };

  for (const PPImplRecord &record : records) {
    if (!record.handler.sym) {
      Err(ctx) << name << ": record without handler";
      continue;
    }
    auto index = computeCellIndexFromSectionOrder(record);
    if (!index)
      continue;
    if (cellOwner[*index]) {
      std::vector<uint64_t> tags = decodeCellIndex(*index);
      auto output = Err(ctx);
      output << "duplicate handler for ";
      printCell(output, tags, specNames);
      output << "\n>>> defined at ";
      printHandlerSrc(output, cellOwner[*index]->handler);
      output << "\n>>> defined at ";
      printHandlerSrc(output, record.handler);
      continue;
    }
    cellOwner[*index] = &record;
    addCellRelocation(*index, record.handler);
  }

  if (desc.defaultHandler.sym) {
    for (size_t i = 0; i < cellOwner.size(); ++i)
      if (!cellOwner[i])
        addCellRelocation(i, desc.defaultHandler);
  } else if (!records.empty() && !errCount(ctx)) {
    for (size_t i = 0; i < cellOwner.size(); ++i) {
      if (cellOwner[i])
        continue;
      std::vector<uint64_t> tags = decodeCellIndex(i);
      auto output = Err(ctx);
      output << "no handler for ";
      printCell(output, tags, specNames);
    }
  }
}

void PPTableSection::verifyFinalLayout() const {
  if (!ctx.arg.isPic)
    return;
  auto startVAs = resolveStartVAs();
  if (startVAs)
    verifyTagValues(*startVAs);
}

void PPTableSection::writeTo(uint8_t *buf) {
  // SHT_NOBITS PIC tables are populated by the dynamic loader.
  if (ctx.arg.isPic)
    return;

  // Clang can resolve a registered entry without loading this table. Its
  // reserved start symbol must address this read-only synthetic section.
  if (getParent()->flags & SHF_WRITE) {
    Err(ctx) << name << ": PP table must be read-only";
    return;
  }
  if (Symbol *start = ctx.symtab->find(("__start_" + name).str())) {
    if (!isa<Defined>(start) || start->getVA(ctx) != getVA(0)) {
      Err(ctx) << name << ": invalid PP table start symbol "
               << start->getName();
      return;
    }
  }

  auto startVAs = resolveStartVAs();
  if (!startVAs)
    return;
  verifyTagValues(*startVAs);

  std::vector<const PPImplRecord *> cellOwner(desc.tableSize);

  for (const PPImplRecord &record : records) {
    if (!record.handler.sym) {
      Err(ctx) << name << ": record without handler";
      continue;
    }
    auto index = computeCellIndex(record, *startVAs);
    if (!index)
      continue;

    if (cellOwner[*index] != nullptr) {
      reportDuplicate(record, *cellOwner[*index], *index, *startVAs);
      continue;
    }

    cellOwner[*index] = &record;
    writeCell(buf, *index,
              record.handler.sym->getVA(ctx, record.handler.addend));
  }

  if (desc.defaultHandler.sym == nullptr)
    reportEmptyCells(cellOwner, *startVAs);
  else
    fillEmptyCells(buf, cellOwner);
}

void PPTableSection::writeCell(uint8_t *buf, uint64_t index,
                               uint64_t va) const {
  uint8_t *cell = buf + index * ctx.arg.wordsize;
  if (ctx.arg.is64)
    write64(ctx, cell, va);
  else
    write32(ctx, cell, va);
}

void PPTableSection::fillEmptyCells(
    uint8_t *buf, ArrayRef<const PPImplRecord *> cellOwner) const {
  uint64_t defaultVA =
      desc.defaultHandler.sym->getVA(ctx, desc.defaultHandler.addend);
  for (size_t i = 0; i < cellOwner.size(); i++) {
    if (!cellOwner[i])
      writeCell(buf, i, defaultVA);
  }
}

std::vector<std::vector<StringRef>>
PPTableSection::resolveSpecNames(ArrayRef<uint64_t> startVAs) const {
  std::vector<std::vector<StringRef>> result(desc.specsStartNames.size());
  for (size_t axis = 0; axis < desc.specsStartNames.size(); axis++) {
    std::vector<StringRef> namesByTag(desc.specsSizes[axis]);
    for (const auto &ppSpecNames : desc.specsNames[axis]) {
      for (size_t k = 0; k < ppSpecNames.names.size(); k++) {
        uint64_t recordAddress =
            ppSpecNames.section->getVA(k * specRecordSize(ctx));
        uint64_t tag = (recordAddress - startVAs[axis]) / specRecordSize(ctx);
        if (tag >= namesByTag.size())
          continue;
        namesByTag[tag] = ppSpecNames.names[k];
      }
    }
    result[axis] = std::move(namesByTag);
  }
  return result;
}

void PPTableSection::reportDuplicate(const PPImplRecord &record,
                                     const PPImplRecord &other,
                                     uint64_t cellIndex,
                                     ArrayRef<uint64_t> startVAs) const {
  std::vector<uint64_t> tags = decodeCellIndex(cellIndex);
  const auto &specNames = resolveSpecNames(startVAs);

  auto output = Err(ctx);
  output << "duplicate handler for ";
  printCell(output, tags, specNames);
  output << "\n>>> defined at ";
  printHandlerSrc(output, other.handler);
  output << "\n>>> defined at ";
  printHandlerSrc(output, record.handler);
}

void PPTableSection::reportEmptyCells(ArrayRef<const PPImplRecord *> cellOwner,
                                      ArrayRef<uint64_t> startVAs) const {
  if (records.empty() || errCount(ctx))
    return;

  const auto &specNames = resolveSpecNames(startVAs);
  for (size_t i = 0; i < cellOwner.size(); ++i) {
    if (cellOwner[i])
      continue;
    std::vector<uint64_t> tags = decodeCellIndex(i);
    auto output = Err(ctx);
    output << "no handler for ";
    printCell(output, tags, specNames);
  }
}

static void printHandlerSrc(ELFSyncStream &s, const PPSymRef &handler) {
  auto *d = dyn_cast<Defined>(handler.sym);
  auto *sec = d ? dyn_cast_or_null<InputSectionBase>(d->section) : nullptr;
  if (!sec) {
    s << handler.sym->getName();
    return;
  }
  s << sec->getSrcMsg(*d, d->value + handler.addend);
}

// __pp_tagval_ symbols are defined from the input order of pp_specs_ sections.
// Check that the final layout gives the same tags.
void PPTableSection::verifyTagValues(ArrayRef<uint64_t> startVAs) const {
  for (size_t axis = 0; axis < desc.specsNames.size(); ++axis) {
    for (const PPSpecNames &specs : desc.specsNames[axis]) {
      for (size_t i = 0; i < specs.names.size(); ++i)
        if (specs.names[i] == "void" &&
            specs.section->getVA(i * specRecordSize(ctx)) != startVAs[axis])
          Err(ctx) << name << ": void specialization must have tag zero";
      forEachMarker(specs.section, [&](StringRef suffix, Defined &marker) {
        auto *tagSym = dyn_cast_or_null<Defined>(
            ctx.symtab->find((tagValuePrefix + suffix).str()));
        if (!tagSym)
          return;
        if (tagSym->section) {
          Err(ctx) << name << ": " << tagSym->getName()
                   << " must be an absolute PP tag";
          return;
        }
        uint64_t markerVA = marker.getVA(ctx);
        if (markerVA < startVAs[axis]) {
          Err(ctx) << name << ": marker " << marker.getName()
                   << " is before " << desc.specsStartNames[axis];
          return;
        }
        uint64_t offset = markerVA - startVAs[axis];
        uint64_t tag = offset / specRecordSize(ctx);
        if (offset % specRecordSize(ctx) != 0 ||
            tag >= desc.specsSizes[axis]) {
          Err(ctx) << name << ": marker " << marker.getName()
                   << " is outside the records in "
                   << desc.specsStartNames[axis];
          return;
        }
        if (tagSym->value != tag)
          Err(ctx) << name << ": " << tagSym->getName() << " is "
                   << tagSym->value << ", but the marker has tag " << tag
                   << " (pp_specs_ sections were reordered)";
      });
    }
  }
}

std::optional<std::vector<uint64_t>> PPTableSection::resolveStartVAs() const {
  std::vector<uint64_t> specsStartVAs;
  for (auto [axis, startName] : llvm::enumerate(desc.specsStartNames)) {
    Symbol *startSym = ctx.symtab->find(startName);
    if (!startSym) {
      Err(ctx) << name << ": symbol " << startName << " not found";
      return std::nullopt;
    }
    uint64_t startVA = startSym->getVA(ctx);
    StringRef suffix = startName;
    if (suffix.consume_front("__start_")) {
      // The dispatcher uses the section span as the row stride. The stop
      // symbol may be absent when all uses of the lookup were optimized out.
      if (Symbol *stopSym = ctx.symtab->find(("__stop_" + suffix).str())) {
        uint64_t bytes = desc.specsSizes[axis] * specRecordSize(ctx);
        if (!isa<Defined>(stopSym) || stopSym->getVA(ctx) - startVA != bytes) {
          Err(ctx) << name << ": invalid PP specialization section span for "
                   << startName;
          return std::nullopt;
        }
      }
    }
    specsStartVAs.push_back(startVA);
  }
  return specsStartVAs;
}

std::optional<uint64_t>
PPTableSection::computeCellIndex(const PPImplRecord &record,
                                 ArrayRef<uint64_t> startVAs) const {
  uint64_t index = 0;
  for (size_t axis = 0; axis < desc.specsStartNames.size(); ++axis) {
    const PPSymRef &marker = record.markers[axis];
    if (!marker.sym) {
      Err(ctx) << name << ": handler " << record.handler.sym->getName()
               << " has no marker for axis " << axis;
      return std::nullopt;
    }
    uint64_t markerVA = marker.sym->getVA(ctx, marker.addend);
    if (markerVA < startVAs[axis]) {
      Err(ctx) << name << ": marker " << marker.sym->getName() << " is before "
               << desc.specsStartNames[axis];
      return std::nullopt;
    }
    uint64_t offset = markerVA - startVAs[axis];
    uint64_t tag = offset / specRecordSize(ctx);
    if (offset % specRecordSize(ctx) != 0) {
      Err(ctx) << name << ": marker " << marker.sym->getName()
               << " does not point to the beginning of a record in "
               << desc.specsStartNames[axis];
      return std::nullopt;
    }
    if (tag >= desc.specsSizes[axis]) {
      Err(ctx) << name << ": marker " << marker.sym->getName() << " is not in "
               << desc.specsStartNames[axis];
      return std::nullopt;
    }
    index = index * desc.specsSizes[axis] + tag;
  }
  return index;
}

std::optional<uint64_t>
PPTableSection::computeCellIndexFromSectionOrder(
    const PPImplRecord &record) const {
  uint64_t index = 0;
  const uint64_t recordSize = specRecordSize(ctx);
  for (size_t axis = 0; axis < desc.specsStartNames.size(); ++axis) {
    if (axis >= record.markers.size() || !record.markers[axis].sym) {
      Err(ctx) << name << ": handler "
               << (record.handler.sym ? record.handler.sym->getName()
                                       : StringRef("<unknown>"))
               << " has no marker for axis " << axis;
      return std::nullopt;
    }

    const PPSymRef &marker = record.markers[axis];
    auto *defined = dyn_cast<Defined>(marker.sym);
    auto *markerSection =
        defined ? dyn_cast_or_null<InputSectionBase>(defined->section)
                : nullptr;
    if (!markerSection) {
      Err(ctx) << name << ": marker " << marker.sym->getName()
               << " is not defined in an input section";
      return std::nullopt;
    }

    uint64_t base = 0;
    std::optional<uint64_t> tag;
    for (const PPSpecNames &specs : desc.specsNames[axis]) {
      if (specs.section == markerSection) {
        uint64_t markerOffset = defined->value;
        if (marker.addend < 0) {
          uint64_t magnitude =
              static_cast<uint64_t>(-(marker.addend + 1)) + 1;
          if (markerOffset < magnitude) {
            Err(ctx) << name << ": marker " << marker.sym->getName()
                     << " points before its input section";
            return std::nullopt;
          }
          markerOffset -= magnitude;
        } else {
          uint64_t addend = static_cast<uint64_t>(marker.addend);
          if (markerOffset > std::numeric_limits<uint64_t>::max() - addend) {
            Err(ctx) << name << ": marker " << marker.sym->getName()
                     << " offset overflows";
            return std::nullopt;
          }
          markerOffset += addend;
        }
        uint64_t sectionSize = specs.section->getSize();
        if (markerOffset >= sectionSize) {
          Err(ctx) << name << ": marker " << marker.sym->getName()
                   << " is not inside a record in "
                   << desc.specsStartNames[axis];
          return std::nullopt;
        }
        if (markerOffset % recordSize != 0) {
          Err(ctx) << name << ": marker " << marker.sym->getName()
                   << " does not point to the beginning of a record in "
                   << desc.specsStartNames[axis];
          return std::nullopt;
        }
        uint64_t sectionTag = markerOffset / recordSize;
        if (sectionTag >= sectionSize / recordSize) {
          Err(ctx) << name << ": marker " << marker.sym->getName()
                   << " is not inside a record in "
                   << desc.specsStartNames[axis];
          return std::nullopt;
        }
        tag = base + sectionTag;
        break;
      }
      base += specs.section->getSize() / recordSize;
    }

    if (!tag || *tag >= desc.specsSizes[axis]) {
      Err(ctx) << name << ": marker " << marker.sym->getName()
               << " is not in " << desc.specsStartNames[axis];
      return std::nullopt;
    }
    index = index * desc.specsSizes[axis] + *tag;
  }
  return index;
}

std::vector<uint64_t> PPTableSection::decodeCellIndex(uint64_t index) const {
  std::vector<uint64_t> tags(desc.specsSizes.size());
  for (size_t axis = tags.size(); axis-- > 0;) {
    tags[axis] = index % desc.specsSizes[axis];
    index /= desc.specsSizes[axis];
  }
  return tags;
}

void PPTableSection::printCell(
    ELFSyncStream &s, ArrayRef<uint64_t> tags,
    ArrayRef<std::vector<StringRef>> specNames) const {
  StringRef methodName = name;
  methodName.consume_front(tablePrefix);
  s << methodName << "<";
  for (size_t axis = 0; axis < tags.size(); axis++) {
    if (axis != 0)
      s << ", ";
    StringRef specName = specNames[axis][tags[axis]];
    if (specName.empty())
      s << tags[axis];
    else
      s << specName;
  }
  s << ">";
}

template <class ELFT, class RelTy>
static void readDescSpecs(const InputFile &file, const InputSectionBase &desc,
                          PPDesc &out, Relocs<RelTy> rels) {
  const uint64_t wordSize = file.ctx.arg.wordsize;
  std::vector<bool> seen(out.specsStartNames.size() + 1, false);
  for (const RelTy &rel : rels) {
    if (rel.r_offset >= desc.getSize() || rel.r_offset % wordSize != 0) {
      Err(file.ctx) << &desc << ": relocation offset " << rel.r_offset
                    << " is outside a pointer-sized descriptor field";
      continue;
    }
    size_t fieldNum = rel.r_offset / wordSize;
    if (fieldNum >= seen.size()) {
      Err(file.ctx) << &desc << ": relocation at offset " << rel.r_offset
                    << " refers to a nonexistent descriptor field";
      continue;
    }
    if (seen[fieldNum]) {
      Err(file.ctx) << &desc << ": multiple relocations for descriptor field "
                    << fieldNum;
      continue;
    }
    seen[fieldNum] = true;
    Symbol &target = file.getRelocTargetSym(rel);
    if (fieldNum == 0) {
      out.defaultHandler = {&target, getAddend<ELFT>(rel)};
      continue;
    }
    StringRef name = target.getName();
    if (!name.starts_with(startSpecsPrefix)) {
      Err(file.ctx) << &desc << ": expected a " << startSpecsPrefix
                    << " symbol for descriptor field " << fieldNum
                    << ", but found " << name;
      continue;
    }
    if (getAddend<ELFT>(rel) != 0) {
      Err(file.ctx) << &desc << ": nonzero addend for specialization-set start "
                    << name;
      continue;
    }
    out.specsStartNames[fieldNum - 1] = name;
  }
  for (size_t fieldNum = 1; fieldNum < seen.size(); ++fieldNum)
    if (!seen[fieldNum])
      Err(file.ctx) << &desc << ": missing relocation for descriptor field "
                    << fieldNum;
}

template <class ELFT, class RelTy>
static void readSpecsNames(const InputFile &file,
                           const InputSectionBase &specsSec,
                           std::vector<StringRef> &out, Relocs<RelTy> rels) {
  const uint64_t wordSize = file.ctx.arg.wordsize;
  const uint64_t recordSize = specRecordSize(file.ctx);
  std::vector<bool> seen(out.size(), false);
  for (const RelTy &rel : rels) {
    // Both fields in a specialization record are pointers. The first points
    // to the name and the second to create_spec; only the name is needed here.
    if (rel.r_offset >= specsSec.getSize() ||
        rel.r_offset % wordSize != 0) {
      Err(file.ctx) << &specsSec << ": relocation offset " << rel.r_offset
                    << " is outside a pointer-sized specialization field";
      continue;
    }
    if (rel.r_offset % recordSize != 0)
      continue;

    size_t index = rel.r_offset / recordSize;
    if (seen[index]) {
      Err(file.ctx) << &specsSec
                    << ": multiple relocations for specialization record "
                    << index << " name field";
      continue;
    }
    seen[index] = true;

    Symbol &sym = file.getRelocTargetSym(rel);
    auto *d = dyn_cast<Defined>(&sym);
    if (!d)
      continue;
    auto *sec = dyn_cast_or_null<InputSectionBase>(d->section);
    if (!sec)
      continue;
    uint64_t offset = d->value + getAddend<ELFT>(rel);
    ArrayRef<uint8_t> data = sec->contentMaybeDecompress();
    if (offset >= data.size())
      continue;
    StringRef text = toStringRef(data).substr(offset);
    out[index] = text.split('\0').first;
  }
}

template <class ELFT, class RelTy>
static void readImplRecords(const InputFile &file,
                            const InputSectionBase &implSec, uint64_t arity,
                            std::vector<PPImplRecord> &out,
                            Relocs<RelTy> rels) {
  const uint64_t wordSize = file.ctx.arg.wordsize;
  const uint64_t recordSize = (1 + arity) * wordSize;
  std::vector<std::vector<bool>> seen(
      out.size(), std::vector<bool>(arity + 1, false));
  for (const RelTy &rel : rels) {
    if (rel.r_offset >= implSec.getSize() || rel.r_offset % wordSize != 0) {
      Err(file.ctx) << &implSec << ": relocation offset " << rel.r_offset
                    << " is outside a pointer-sized implementation field";
      continue;
    }
    size_t recordNum = rel.r_offset / recordSize;
    size_t fieldNum = (rel.r_offset % recordSize) / wordSize;
    if (recordNum >= out.size()) {
      Err(file.ctx) << &implSec << ": relocation at offset " << rel.r_offset
                    << " refers to a nonexistent implementation record";
      continue;
    }
    if (fieldNum > arity) {
      Err(file.ctx) << &implSec << ": relocation at offset " << rel.r_offset
                    << " refers to a nonexistent implementation field";
      continue;
    }
    if (seen[recordNum][fieldNum]) {
      Err(file.ctx) << &implSec << ": multiple relocations for record "
                    << recordNum << " field " << fieldNum;
      continue;
    }
    seen[recordNum][fieldNum] = true;
    if (fieldNum == 0) {
      out[recordNum].handler = {&file.getRelocTargetSym(rel),
                                getAddend<ELFT>(rel)};
      continue;
    }
    out[recordNum].markers[fieldNum - 1] = {&file.getRelocTargetSym(rel),
                                            getAddend<ELFT>(rel)};
  }
}

static PPInputs collectPPSections(Ctx &ctx) {
  PPInputs result;
  for (const InputSectionBase *is : ctx.inputSections) {
    if (!(is->isLive())) {
      continue;
    }
    StringRef name = is->name;
    if (name.consume_front(descPrefix)) {
      result.descSections.insert(is);
    } else if (name.consume_front(specsPrefix)) {
      if (is->getSize() % specRecordSize(ctx) != 0) {
        Err(ctx) << is << ": size " << is->getSize()
                 << " is not a multiple of the record size "
                 << specRecordSize(ctx);
        continue;
      }
      uint64_t sectionCount = is->getSize() / specRecordSize(ctx);
      uint64_t &totalCount = result.sizeBySpecName[name];
      if (sectionCount > std::numeric_limits<uint64_t>::max() - totalCount) {
        Err(ctx) << is << ": total PPC specialization-set size overflows";
        continue;
      }
      totalCount += sectionCount;
      result.sectionsBySpecName[name].push_back(is);
    } else if (name.consume_front(implPrefix)) {
      result.impls[name].push_back(is);
    }
  }
  return result;
}

template <class ELFT>
static std::vector<PPImplRecord>
collectImplRecords(Ctx &ctx, ArrayRef<const InputSectionBase *> implSecs,
                   uint64_t numSpecs) {
  std::vector<PPImplRecord> records;

  size_t recordSize = (1 + numSpecs) * ctx.arg.wordsize;
  for (const InputSectionBase *implSec : implSecs) {
    if (implSec->getSize() % recordSize != 0) {
      Err(ctx) << implSec << ": size " << implSec->getSize()
               << " is not a multiple of the PPC implementation record size "
               << recordSize;
      continue;
    }
    std::vector<PPImplRecord> implRecords(implSec->getSize() / recordSize);
    for (size_t i = 0; i < implRecords.size(); ++i) {
      implRecords[i].markers.resize(numSpecs);
      implRecords[i].section = implSec;
      implRecords[i].offset = i * recordSize;
    }
    invokeOnRelocs(*implSec, readImplRecords<ELFT>, *implSec->file, *implSec,
                   numSpecs, implRecords);
    records.insert(records.end(), implRecords.begin(), implRecords.end());
  }
  return records;
}

template <class ELFT>
static std::optional<PPDesc>
parseDesc(Ctx &ctx, const InputSectionBase &desc,
          const DenseMap<StringRef, uint64_t> &specsSizes,
          const DenseMap<StringRef, std::vector<const InputSectionBase *>>
              &sectionsBySpecName) {
  const uint64_t wordSize = ctx.arg.wordsize;
  if (desc.getSize() < wordSize || desc.getSize() % wordSize != 0) {
    Err(ctx) << &desc << ": size " << desc.getSize()
             << " is not a whole number of pointer-sized descriptor fields";
    return std::nullopt;
  }

  PPDesc result{};
  result.specsStartNames.resize(desc.getSize() / wordSize - 1);
  invokeOnRelocs(desc, readDescSpecs<ELFT>, *desc.file, desc, result);
  if (errCount(ctx))
    return std::nullopt;

  result.tableSize = 1;
  for (const auto &name : result.specsStartNames) {
    StringRef nameCpy = name;
    if (!nameCpy.consume_front(startSpecsPrefix) || nameCpy.empty()) {
      Err(ctx) << &desc << ": invalid specialization-set start symbol " << name;
      return std::nullopt;
    }
    auto sizeIt = specsSizes.find(nameCpy);
    auto sectionsIt = sectionsBySpecName.find(nameCpy);
    if (sizeIt == specsSizes.end() || sectionsIt == sectionsBySpecName.end()) {
      Err(ctx) << &desc << ": specialization set " << nameCpy
               << " has no live pp_specs_ section";
      return std::nullopt;
    }
    uint64_t specSize = sizeIt->second;
    if (specSize == 0) {
      Err(ctx) << &desc << ": specialization set " << nameCpy << " is empty";
      return std::nullopt;
    }
    if (result.tableSize >
        std::numeric_limits<size_t>::max() / specSize) {
      Err(ctx) << &desc << ": dispatch-table size overflows size_t";
      return std::nullopt;
    }
    result.tableSize *= specSize;
    if (result.tableSize >
        std::numeric_limits<size_t>::max() / wordSize) {
      Err(ctx) << &desc << ": dispatch-table byte size overflows size_t";
      return std::nullopt;
    }

    std::vector<PPSpecNames> specNames;
    for (const auto *sec : sectionsIt->second) {
      std::vector<StringRef> names(sec->getSize() / specRecordSize(ctx));
      invokeOnRelocs(*sec, readSpecsNames<ELFT>, *sec->file, *sec, names);
      specNames.push_back({sec, std::move(names)});
    }
    result.specsSizes.push_back(specSize);
    result.specsNames.push_back(std::move(specNames));
  }
  return result;
}

// For every marker __pp_marker_<X> define the absolute symbol
// __pp_tagval_<X> = tag, if something refers to it.
static void defineTagValues(Ctx &ctx, const PPInputs &inputs) {
  for (const auto &[gen, sections] : inputs.sectionsBySpecName) {
    uint64_t base = 0;
    const uint64_t recordSize = specRecordSize(ctx);
    for (const InputSectionBase *sec : sections) {
      forEachMarker(sec, [&](StringRef suffix, Defined &marker) {
        if (marker.value >= sec->getSize() ||
            marker.value % recordSize != 0) {
          Err(ctx) << sec << ": marker " << marker.getName()
                   << " does not point to a record in pp_specs_" << gen;
          return;
        }
        Symbol *tagSym = ctx.symtab->find((tagValuePrefix + suffix).str());
        if (!tagSym || tagSym->isDefined() || tagSym->isCommon())
          return;
        uint64_t tag = base + marker.value / recordSize;
        ctx.synthesizedSymbols.push_back(tagSym);
        tagSym->resolve(ctx, Defined{ctx, ctx.internalFile, StringRef(),
                                     STB_GLOBAL, STV_HIDDEN, STT_NOTYPE, tag,
                                     /*size=*/0, nullptr});
        tagSym->isUsedInRegularObj = true;
      });
      base += sec->getSize() / specRecordSize(ctx);
    }
  }
}

template <class ELFT> void elf::createPPTables(Ctx &ctx) {
  PPInputs ppSections = collectPPSections(ctx);
  if (errCount(ctx))
    return;
  defineTagValues(ctx, ppSections);
  if (errCount(ctx))
    return;
  DenseMap<StringRef, const InputSectionBase *> descSectionsByName;
  for (const InputSectionBase *is : ppSections.descSections) {
    StringRef name = is->name;
    name.consume_front(descPrefix);
    if (descSectionsByName.count(name)) {
      Err(ctx) << is << ": duplicate PPC descriptor for " << name;
      continue;
    }
    descSectionsByName.try_emplace(name, is);

    std::optional<PPDesc> parsedDesc =
        parseDesc<ELFT>(ctx, *is, ppSections.sizeBySpecName,
                        ppSections.sectionsBySpecName);
    if (!parsedDesc)
      continue;
    PPDesc descInfo = std::move(*parsedDesc);

    uint64_t numSpecs = descInfo.specsStartNames.size();

    auto impl = ppSections.impls.find(name);
    std::vector<PPImplRecord> records;
    if (impl != ppSections.impls.end()) {
      records = collectImplRecords<ELFT>(ctx, impl->second, numSpecs);
    }

    // PP-table entries are direct function-address references. Mark IFUNC
    // handlers before postScanRelocations so LLD creates their canonical PLT
    // entries (and the associated IRELATIVE relocations).
    auto markIfuncHandler = [](Symbol *sym) {
      if (sym && sym->isGnuIFunc())
        sym->setFlags(HAS_DIRECT_RELOC);
    };
    markIfuncHandler(descInfo.defaultHandler.sym);
    for (const PPImplRecord &record : records)
      markIfuncHandler(record.handler.sym);

    if (records.empty() && descInfo.defaultHandler.sym == nullptr) {
      auto warn = Warn(ctx);
      warn << "no handlers for " << name << "\n>>> declared in ";
      if (Defined *d = is->getEnclosingSymbol(0))
        warn << is->getSrcMsg(*d, 0);
      else
        warn << is->file;
    }

    ctx.in.ppTables.push_back(make<PPTableSection>(
        ctx, name, std::move(descInfo), std::move(records)));
    ctx.inputSections.push_back(ctx.in.ppTables.back());
  }
  for (const auto &[name, sections] : ppSections.impls) {
    if (descSectionsByName.count(name))
      continue;
    for (const InputSectionBase *sec : sections)
      Err(ctx) << sec << ": PPC implementation section has no pp_desc_"
               << name << " descriptor";
  }
}

template void elf::createPPTables<ELF32LE>(Ctx &ctx);
template void elf::createPPTables<ELF32BE>(Ctx &ctx);
template void elf::createPPTables<ELF64LE>(Ctx &ctx);
template void elf::createPPTables<ELF64BE>(Ctx &ctx);
