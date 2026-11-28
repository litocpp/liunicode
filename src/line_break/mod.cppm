export module liunicode:line_break;
export import :types;
using namespace rstd::prelude;

export namespace liunicode
{
// Positions between code points, excluding the start and including the end of nonempty input.
auto line_breaks(slice<unsigned> points) -> Result<Vec<usize>, Error>;
auto is_hard_line_break(unsigned cp) -> bool;
} // namespace liunicode
