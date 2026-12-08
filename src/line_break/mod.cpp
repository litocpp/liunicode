module liunicode;
import :data.line_break;
import :tables;
using namespace rstd::prelude;

namespace liunicode
{
namespace
{
using namespace data_line_break;
using enum LineClass;
constexpr auto edge = static_cast<LineClass>(LineClassMask);

template<class... Classes>
auto matches(LineClass value, Classes... classes) -> bool {
    return ((value == classes) || ...);
}

auto classification(unsigned cp) -> unsigned {
    if (cp < 128) return slice<unsigned short>::from_array(AsciiLineBreak)[usize(cp)];
    const auto row = tables::mapping(storage, LineBreakTable, cp, false);
    return row.size && cp - row.key <= row.values[usize(0)] ? row.values[usize(1)] : 0;
}

auto hard(LineClass value) -> bool {
    return matches(value, BK, CR, LF, NL);
}
auto alphabetic(LineClass value) -> bool {
    return matches(value, AL, HL);
}
auto hangul(LineClass value) -> bool {
    return matches(value, JL, JV, JT, H2, H3);
}

struct LineUnit {
    usize     start {};
    LineClass kind { edge };
    unsigned  flags {};
    bool      ends_in_joiner {};

    auto has(unsigned flag) const -> bool { return (flags & flag) != 0; }
    auto aksara() const -> bool { return matches(kind, AK, AS) || has(DottedCircle); }
};

struct Prefix {
    usize non_space;
    bool  number {};
    bool  closed_number {};
    bool  odd_regional {};

    void append(const LineUnit& unit, usize index) {
        const auto kind = unit.kind;
        if (kind != SP) non_space = index;
        closed_number = number && matches(kind, CL, CP);
        number        = kind == NU || (number && matches(kind, SY, IS));
        odd_regional  = kind == RI && ! odd_regional;
    }
};

auto allows_break(slice<LineUnit> units, usize index, const Prefix& prefix) -> bool {
    const LineUnit absent;
    const auto&    left       = units[index - usize(1)];
    const auto&    right      = units[index];
    const auto&    previous   = index >= usize(2) ? units[index - usize(2)] : absent;
    const auto&    next       = index + usize(1) < units.len() ? units[index + usize(1)] : absent;
    const auto& before_spaces = prefix.non_space < units.len() ? units[prefix.non_space] : absent;
    const auto  a = left.kind, b = right.kind;

    // UAX #14 rules are applied in order. LB9 and LB10 are handled when forming the units.
    if (hard(a)) return a != CR || b != LF;
    if (hard(b) || matches(b, SP, ZW)) return false;
    if (before_spaces.kind == ZW) return true;
    if (left.ends_in_joiner) return false;
    if (a == WJ || b == WJ || a == GL) return false;
    if (b == GL && ! matches(a, SP, HY, HH)) return false;
    if (matches(b, CL, CP, EX, SY) || before_spaces.kind == OP) return false;

    if (before_spaces.kind == QU && before_spaces.has(InitialQuote)) {
        const auto preceding =
            prefix.non_space == usize() ? edge : units[prefix.non_space - usize(1)].kind;
        if (hard(preceding) || matches(preceding, edge, OP, QU, GL, SP, ZW)) return false;
    }
    if (b == QU && right.has(FinalQuote) &&
        (hard(next.kind) || matches(next.kind, edge, SP, GL, WJ, CL, QU, CP, EX, IS, SY, ZW)))
        return false;
    if (a == SP && b == IS && next.kind == NU) return true;
    if (b == IS) return false;
    if (matches(before_spaces.kind, CL, CP) && b == NS) return false;
    if (before_spaces.kind == B2 && b == B2) return false;
    if (a == SP) return true;

    if (b == QU && ! right.has(InitialQuote)) return false;
    if (a == QU && ! left.has(FinalQuote)) return false;
    if (b == QU && (! left.has(EastAsian) || ! next.has(EastAsian))) return false;
    if (a == QU && (! previous.has(EastAsian) || ! right.has(EastAsian))) return false;
    if (a == CB || b == CB) return true;
    if (matches(a, HY, HH) && alphabetic(b) &&
        (hard(previous.kind) || matches(previous.kind, edge, SP, ZW, CB, GL)))
        return false;
    if (matches(b, BA, HH, HY, NS) || a == BB) return false;
    if (previous.kind == HL && matches(a, HY, HH) && b != HL) return false;
    if (a == SY && b == HL) return false;
    if (b == IN) return false;
    if ((alphabetic(a) && b == NU) || (a == NU && alphabetic(b))) return false;
    if ((a == PR && matches(b, ID, EB, EM)) || (matches(a, ID, EB, EM) && b == PO)) return false;
    if ((matches(a, PR, PO) && alphabetic(b)) || (alphabetic(a) && matches(b, PR, PO)))
        return false;

    if (matches(b, PR, PO) && (prefix.number || prefix.closed_number)) return false;
    if (matches(a, PR, PO) && b == OP &&
        (next.kind == NU ||
         (next.kind == IS && index + usize(2) < units.len() && units[index + usize(2)].kind == NU)))
        return false;
    if (b == NU && (matches(a, PR, PO, HY, IS) || prefix.number)) return false;

    if (a == JL && matches(b, JL, JV, H2, H3)) return false;
    if (matches(a, JV, H2) && matches(b, JV, JT)) return false;
    if (matches(a, JT, H3) && b == JT) return false;
    if ((hangul(a) && b == PO) || (a == PR && hangul(b))) return false;
    if (alphabetic(a) && alphabetic(b)) return false;
    if (a == AP && right.aksara()) return false;
    if (left.aksara() && matches(b, VF, VI)) return false;
    if (previous.aksara() && a == VI && (b == AK || right.has(DottedCircle))) return false;
    if (left.aksara() && right.aksara() && next.kind == VF) return false;
    if (a == IS && alphabetic(b)) return false;
    if ((alphabetic(a) || a == NU) && b == OP && ! right.has(EastAsian)) return false;
    if (a == CP && ! left.has(EastAsian) && (alphabetic(b) || b == NU)) return false;
    if (a == RI && b == RI && prefix.odd_regional) return false;
    if ((a == EB || left.has(PotentialEmoji)) && b == EM) return false;
    return true;
}
} // namespace

auto is_hard_line_break(unsigned cp) -> bool {
    return cp <= LastHardLineBreak &&
           hard(static_cast<LineClass>(classification(cp) & LineClassMask));
}

auto line_breaks(slice<unsigned> points) -> Result<Vec<usize>, Error> {
    Vec<LineUnit> units;
    units.reserve(points.len());
    for (usize index {}; index < points.len(); ++index) {
        const auto cp = points[index];
        if (cp > 0x10ffff) return Err(Error::InvalidCodePoint);
        const auto properties = classification(cp);
        const auto kind       = static_cast<LineClass>(properties & LineClassMask);
        if (matches(kind, CM, ZWJ)) {
            if (! units.is_empty()) {
                auto& back = units[units.len() - usize(1)];
                if (! hard(back.kind) && ! matches(back.kind, SP, ZW)) {
                    back.ends_in_joiner = kind == ZWJ;
                    continue;
                }
            }
            units.push({ index, AL, 0, kind == ZWJ });
        } else {
            units.push({ index, kind, properties, false });
        }
    }
    Vec<usize> result;
    Prefix     prefix { units.len() };
    for (usize i { 1 }; i < units.len(); ++i) {
        prefix.append(units[i - usize(1)], i - usize(1));
        if (allows_break(units.as_slice(), i, prefix)) result.push(usize(units[i].start));
    }
    if (! points.is_empty()) result.push(points.len());
    return Ok(rstd::move(result));
}
} // namespace liunicode
