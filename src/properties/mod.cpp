module liunicode;
import :data.properties;
import :tables;
using namespace rstd::prelude;
namespace liunicode
{
using namespace data_properties;
using namespace tables;
namespace
{
auto compare(slice<u16> text, slice<char> ascii) -> int {
    rstd::size_t index {};
    while (index < text.len().to_primitive() && index < ascii.len().to_primitive() &&
           ascii[usize(index)] &&
           text[usize(index)].to_primitive() == static_cast<unsigned char>(ascii[usize(index)]))
        ++index;
    bool ascii_end = index == ascii.len().to_primitive() || ! ascii[usize(index)];
    if (index == text.len().to_primitive()) return ascii_end ? 0 : -1;
    if (ascii_end) return 1;
    return text[usize(index)].to_primitive() < static_cast<unsigned char>(ascii[usize(index)]) ? -1
                                                                                               : 1;
}

template<rstd::size_t N>
auto alias(const Alias (&aliases)[N], slice<u16> name) -> Option<unsigned> {
    auto  entries = slice<Alias>::from_array(aliases);
    auto  names   = slice<char>::from_array(Names);
    usize first {}, last = entries.len();
    while (first < last) {
        auto        middle = first + (last - first) / usize(2);
        const auto& entry  = entries[middle];
        usize       offset(entry.name);
        auto        order = compare(name, names.subslice(offset, names.len() - offset));
        if (order < 0)
            last = middle;
        else if (order > 0)
            first = middle + usize(1);
        else
            return Some(unsigned(entry.property));
    }
    return None<unsigned>();
}
} // namespace
auto property(PropertyGroup group, slice<u16> name) -> Option<Property> {
    Option<unsigned> index;
    switch (group) {
    case PropertyGroup::Binary: index = alias(BinaryAliases, name); break;
    case PropertyGroup::GeneralCategory: index = alias(CategoryAliases, name); break;
    case PropertyGroup::Script: index = alias(ScriptAliases, name); break;
    case PropertyGroup::ScriptExtensions: index = alias(ExtensionAliases, name); break;
    case PropertyGroup::Strings: index = alias(StringAliases, name); break;
    }
    return index.is_some() ? Some(Property(*index, group == PropertyGroup::Strings))
                           : None<Property>();
}
auto Property::contains(unsigned cp) const -> bool {
    return valid_ && ! strings_ && tables::contains(storage, index_, cp);
}
auto Property::maximum_length() const -> unsigned {
    return valid_ ? (strings_ ? slice<unsigned>::from_array(StringLengths)[usize(index_)] : 1) : 0;
}
auto Property::contains_sequence(slice<u32> codepoints, bool ignore_case) const -> bool {
    if (! valid_ || ! strings_) return false;
    auto node = slice<unsigned>::from_array(StringRoots)[usize(static_cast<unsigned>(ignore_case))];
    for (auto point : codepoints) {
        auto cp = point.to_primitive();
        if (cp > 0x10ffff) return false;
        if (ignore_case) cp = simple_case_fold(cp);
        auto child =
            mapping(storage, StringEdgesTable, (static_cast<unsigned long long>(node) << 21) | cp);
        if (! child.size) return false;
        node = child.values[usize(0)];
    }
    return (slice<unsigned char>::from_array(StringMasks)[usize(node)] & (1u << index_)) != 0;
}
} // namespace liunicode
