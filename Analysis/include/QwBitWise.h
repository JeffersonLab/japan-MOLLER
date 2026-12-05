/*!
 * @file   QwBitWise.h
 * @brief  Contains bitwise operations and memory management
 */

#include <cstdint>
/*@brief Checks to see if the memory address is aligned
 *@tparam ByteAlignment Alignment Requirement
 *@param [in] memory address to check for alignent
 *@return True = Aligned, False = Unaligned
 */
template<std::size_t ByteAlignment>
[[nodiscard]] bool CheckMemAlignment(void const* ptr)
{
	static_assert( (ByteAlignment > 0) && ((ByteAlignment & (ByteAlignment-1)) == 0),
					"ByteAlignment must be a power of two.");
	std::uintptr_t const addr = reinterpret_cast<std::uintptr_t>( ptr );
	return (addr & (ByteAlignment-1)) == 0;
}
