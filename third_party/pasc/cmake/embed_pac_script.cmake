file(READ "${INPUT}" _HEX HEX)
string(LENGTH "${_HEX}" _HEX_LEN)
math(EXPR _BYTE_COUNT "${_HEX_LEN} / 2")

string(REGEX REPLACE "([0-9a-f][0-9a-f])" "std::byte{0x\\1}, " _BYTES "${_HEX}")

set(_CONTENT "#pragma once\n#include <array>\n#include <cstddef>\n\ninline constexpr size_t ${SYMBOL}Size = ${_BYTE_COUNT};\ninline constexpr std::array<std::byte, ${_BYTE_COUNT}> ${SYMBOL} = {\n    ${_BYTES}\n};\n")

file(WRITE "${OUTPUT}" "${_CONTENT}")
