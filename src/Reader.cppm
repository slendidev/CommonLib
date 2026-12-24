export module CommonLib:Reader;

import :Errors;
import :Result;
import :Span;
import :Types;
import :TypeTraits;

export namespace CL {

using ReadError = Errors;

template<typename R>
concept Reader = requires(R &reader, Span<char> bytes) {
	{ reader.read(bytes) } -> SameAs<Result<usize, ReadError>>;
};

}
