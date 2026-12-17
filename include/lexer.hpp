/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <fstream>
#include <charconv>
#include <string_view>
#include <limits>
#include <string>
#include <utility>
#include <map>

#if defined(__MINGW32__) && __LDBL_MANT_DIG__ > __DBL_MANT_DIG__
#include <cerrno>
#include <clocale>
#include <cmath>
#include <cstdlib>
#include <type_traits>
#endif

#include <token_info.hpp>
#include <error.hpp>
#include <arithmetic_type.hpp>

namespace ezcfg
{
	namespace detail
	{
		inline std::string tokenPreview(std::string_view text)
		{
			constexpr std::size_t limit = 64;
			constexpr char hex[] = "0123456789ABCDEF";
			std::string preview;
			for (unsigned char ch : text.substr(0, limit))
			{
				switch (ch)
				{
				case '\n': preview += "\\n"; break;
				case '\r': preview += "\\r"; break;
				case '\t': preview += "\\t"; break;
				case '\\': preview += "\\\\"; break;
				default:
					if (ch >= ' ' && ch <= '~') preview += static_cast<char>(ch);
					else
					{
						preview += "\\x";
						preview += hex[ch >> 4];
						preview += hex[ch & 15];
					}
				}
			}
			if (text.size() > limit) preview += "...";
			return preview;
		}
	}

	class Lexer
	{
		static constexpr int eof = std::char_traits<char>::eof();

		struct Location
		{
			std::size_t line = 1;
			std::size_t column = 1;
		};

		class Cursor
		{
		public:
			void reset(std::string source)
			{
				bytes = std::move(source);
				offset = 0;
				position = {};
			}

			Location location() const { return position; }

			// Logical input removes line splices; raw literals only normalize newlines.
			int peek()
			{
				while (isSplice(offset))
					consumeNewline(offset + 1);
				return byteAt(offset);
			}

			int peekNext()
			{
				const int ch = peek();
				if (ch == eof) return eof;
				auto next = ch == '\n' ? afterNewline(offset) : offset + 1;
				while (isSplice(next))
					next = afterNewline(next + 1);
				return byteAt(next);
			}

			int get() { return advance(peek()); }

			int peekRaw() const { return byteAt(offset); }

			int getRaw() { return advance(peekRaw()); }

		private:
			int advance(int ch)
			{
				if (ch == '\n')
					consumeNewline(offset);
				else if (ch != eof)
				{
					++offset;
					++position.column;
				}
				return ch;
			}

			int byteAt(std::size_t index) const
			{
				if (index >= bytes.size()) return eof;
				const auto ch = static_cast<unsigned char>(bytes[index]);
				return ch == '\r' ? '\n' : ch;
			}

			bool isSplice(std::size_t index) const
			{ return byteAt(index) == '\\' && byteAt(index + 1) == '\n'; }

			std::size_t afterNewline(std::size_t index) const
			{ return index + (bytes[index] == '\r' && index + 1 < bytes.size() && bytes[index + 1] == '\n' ? 2 : 1); }

			void consumeNewline(std::size_t index)
			{
				offset = afterNewline(index);
				++position.line;
				position.column = 1;
			}

			std::string bytes;
			std::size_t offset = 0;
			Location position;
		};

		void skipBlockComment()
		{
			const auto start = stream.location();
			stream.get();
			stream.get();
			for (int ch = stream.get(); ch != eof; ch = stream.get())
			{
				if (ch == '*' && stream.peek() == '/')
				{
					stream.get();
					return;
				}
			}
			throw ParseError(file_name, start.line, start.column, "Lexical error: Unterminated block comment");
		}

		int skipTrivia()
		{
			while (true)
			{
				const int ch = stream.peek();
				switch (ch)
				{
				case ' ': case '\t': case '\v': case '\f': case '\n':
					stream.get();
					break;
				case '/':
					switch (stream.peekNext())
					{
					case '*':
						skipBlockComment();
						continue;
					case '/':
						break;
					default:
						return ch;
					}
					[[fallthrough]];
				case '#':
					while (stream.peek() != '\n' && stream.peek() != eof)
						stream.get();
					break;
				default:
					return ch;
				}
			}
		}

		bool startsString(int ch)
		{ return ch == '"' || (ch == 'R' && stream.peekNext() == '"'); }

		static bool identifierStart(int ch)
		{ return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_'; }

		enum CharacterSetName
		{
			BIN,
			DEC,
			HEX
		};

		inline bool binarySet()
		{
			const int ch = stream.peek();
			return ch == '0' || ch == '1';
		}

		inline bool octalSet()
		{
			const int ch = stream.peek();
			return ch >= '0' && ch <= '7';
		}

		inline bool decimalSet()
		{
			const int ch = stream.peek();
			return ch >= '0' && ch <= '9';
		}

		inline bool hexadecimalSet()
		{
			const int ch = stream.peek();
			return (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F') || (ch >= '0' && ch <= '9');
		}

		inline bool identifierSet()
		{
			const int ch = stream.peek();
			return identifierStart(ch) || (ch >= '0' && ch <= '9');
		}

		inline bool dcharSet()
		{
			const auto ch = stream.peekRaw();
			return ch > ' ' && ch != '(' && ch != ')' && ch != '\\';
		}


		template<CharacterSetName name> struct CharacterSetInfo;

		template<CharacterSetName set_name>
		void recognizeCS(std::string& seq)
		{
			if ((this->*CharacterSetInfo<set_name>::isInSet)())
				do seq.push_back(stream.get());
				while ((this->*CharacterSetInfo<set_name>::isInSet)());
			else lexError(CharacterSetInfo<set_name>::info);
		}

		template<CharacterSetName set_name>
		bool consumeDigits(bool have_digit = false)
		{
			while ((this->*CharacterSetInfo<set_name>::isInSet)())
			{
				token_text.push_back(stream.get());
				have_digit = true;
			}
			while (have_digit && stream.peek() == '\'')
			{
				stream.get();
				recognizeCS<set_name>(token_text);
			}
			return have_digit;
		}

		char charToNum(char c)
		{
			if (c >= '0' && c <= '9')
				return c - '0';
			if (c >= 'A' && c <= 'Z')
				return c - 'A' + 10;
			if (c >= 'a' && c <= 'z')
				return c - 'a' + 10;

			lexError("Internal error: charToNum");
		}

		char escapeSequences()
		{
			stream.get();
			const auto next = [&] { return stream.get(); };
			switch (stream.peek())
			{
			case eof:
			case '\n':
				lexError("Unterminated escape sequence");
			case 'a': next(); return '\a';
			case 'b': next(); return '\b';
			case 'f': next(); return '\f';
			case 'n': next(); return '\n';
			case 'r': next(); return '\r';
			case 't': next(); return '\t';
			case 'v': next(); return '\v';
			case 'x':
			{
				next();
				std::string result;
				recognizeCS<HEX>(result);
				if (result.size() == 1)
					return charToNum(result.back());
				else
					return charToNum(*(result.end() - 2)) * 16 + charToNum(result.back());
			}
			default:
				if (octalSet())
				{
					int result = next() - '0';
					for (int i = 1; i < 3 && octalSet(); ++i)
						result = result * 8 + next() - '0';
					if (result > 255) lexError("Octal escape out of range");
					return static_cast<char>(result);
				}
				return static_cast<char>(next());
			}
		}


		void recognizeCharacter()
		{
			stream.get();
			switch (stream.peek())
			{
			case '\'':
				lexError("Void character");
			case '\n':
				lexError("Received \\n between ''");
			case eof:
				lexError("Unterminated character literal");
			case '\\':
				number = escapeSequences();
				break;
			default:
				number = static_cast<char>(stream.get());
				break;
			}
			const int ch = stream.get();
			if (ch == eof) lexError("Unterminated character literal");
			if (ch != '\'')
				lexError("Expected the character '");
		}

		void recognizeRawString()
		{
			stream.get(); // R
			stream.get(); // "

			char delimiter[16];
			std::size_t length = 0;
			while (dcharSet())
			{
				if (length == sizeof delimiter) lexError("Raw string delimiter is too long");
				delimiter[length++] = static_cast<char>(stream.getRaw());
			}
			const int opening = stream.getRaw();
			if (opening == eof) lexError("Unterminated raw string");
			if (opening != '(')
				lexError("Expected the character ( in raw string");
			while (true)
			{
				const int ch = stream.getRaw();
				if (ch == eof) lexError("Unterminated raw string");
				if (ch == ')')
				{
					std::size_t matched = 0;
					while (matched < length && stream.peekRaw() == static_cast<unsigned char>(delimiter[matched]))
					{
						stream.getRaw();
						++matched;
					}
					if (matched == length && stream.peekRaw() == '"')
					{
						stream.getRaw();
						return;
					}
					token_text += ')';
					token_text.append(delimiter, matched);
				}
				else token_text.push_back(static_cast<char>(ch));
			}
		}

		void recognizeSingleString()
		{
			stream.get();

			while (true)
			{
				switch (stream.peek())
				{
				case '"':
					stream.get();
					return;
				case '\n':
					lexError(R"(Received \n between "")");
				case eof:
					lexError("Unterminated string literal");
				case '\\':
					token_text.push_back(escapeSequences());
					break;
				default:
					token_text.push_back(static_cast<char>(stream.get()));
					break;
				}
			}
		}

		void recognizeMultiString(int ch)
		{
			const auto first = token_start;
			do
			{
				token_start = stream.location();
				if (ch == '"')
					recognizeSingleString();
				else
					recognizeRawString();
				ch = skipTrivia();
			} while (startsString(ch));
			token_start = first;
		}

		void recognizeID()
		{
			do token_text.push_back(stream.get());
			while (identifierSet());

			if (token_text == "true")
			{
				current_token = Token::INT;
				number = true;
			}
			else if (token_text == "false")
			{
				current_token = Token::INT;
				number = false;
			}
			else
				current_token = Token::ID;
		}

		template<class... Ts>
		bool selectInteger(unsigned long long value)
		{
			return ((value <= static_cast<unsigned long long>(std::numeric_limits<Ts>::max()) &&
				(number = static_cast<Ts>(value), true)) || ...);
		}

		void readInteger(std::string_view digits, std::string_view suffix, int base)
		{
			unsigned long long value;
			const auto end = digits.data() + digits.size();
			const auto result = std::from_chars(digits.data(), end, value, base);
			if (result.ec == std::errc::result_out_of_range) lexError("Integer literal out of range");
			if (result.ec != std::errc{} || result.ptr != end) lexError("Invalid integer literal");

			bool is_unsigned = false;
			if (suffix.starts_with('u') || suffix.starts_with('U'))
			{
				is_unsigned = true;
				suffix.remove_prefix(1);
			}
			else if (suffix.ends_with('u') || suffix.ends_with('U'))
			{
				is_unsigned = true;
				suffix.remove_suffix(1);
			}

			bool fits;
			if (suffix == "z" || suffix == "Z")
			{
				using SignedSize = std::make_signed_t<std::size_t>;
				fits = is_unsigned ? selectInteger<std::size_t>(value)
					: base == 10 ? selectInteger<SignedSize>(value)
					: selectInteger<SignedSize, std::size_t>(value);
			}
			else if (suffix == "ll" || suffix == "LL")
				fits = is_unsigned ? selectInteger<unsigned long long>(value)
					: base == 10 ? selectInteger<long long>(value)
					: selectInteger<long long, unsigned long long>(value);
			else if (suffix == "l" || suffix == "L")
				fits = is_unsigned ? selectInteger<unsigned long, unsigned long long>(value)
					: base == 10 ? selectInteger<long, long long>(value)
					: selectInteger<long, unsigned long, long long, unsigned long long>(value);
			else if (suffix.empty())
				fits = is_unsigned ? selectInteger<unsigned int, unsigned long, unsigned long long>(value)
					: base == 10 ? selectInteger<int, long, long long>(value)
					: selectInteger<int, unsigned int, long, unsigned long, long long, unsigned long long>(value);
			else
				lexError("Invalid integer literal suffix");

			if (!fits) lexError("Integer literal out of range for its suffix");
			current_token = Token::INT;
		}

		static bool floatUnderflow(std::string_view digits, std::chars_format format)
		{
			const bool hex = format == std::chars_format::hex;
			const auto marker = digits.find_first_of(hex ? "pP" : "eE");
			const auto significand = digits.substr(0, marker);
			const auto first = significand.find_first_not_of("0.");
			if (first == significand.npos) return true;

			unsigned long long exponent = 0;
			bool negative = false;
			if (marker != digits.npos)
			{
				auto text = digits.substr(marker + 1);
				negative = text.starts_with('-');
				if (negative || text.starts_with('+')) text.remove_prefix(1);
				const auto result = std::from_chars(text.data(), text.data() + text.size(), exponent);
				if (result.ec == std::errc::result_out_of_range) return negative;
			}

			const auto dot = significand.find('.');
			const auto before = dot == significand.npos ? significand.size() : dot;
			const auto unit = hex ? 4u : 1u;
			// Called only for out-of-range values: distinguishing below/above one
			// does not require the exact magnitude within the first nonzero digit.
			if (first > before)
				return negative || exponent / unit < first - before;
			const auto place = before - first - 1;
			return negative && (exponent / unit > place ||
				(exponent / unit == place && exponent % unit != 0));
		}

		template<class T>
		T readFloat(std::string_view digits, std::chars_format format)
		{
#if defined(__MINGW32__) && __LDBL_MANT_DIG__ > __DBL_MANT_DIG__
			if constexpr (std::is_same_v<T, long double>)
			{
				// MinGW libstdc++ parses long double through double. strtold needs
				// the original 0x prefix and the current locale's decimal point.
				std::string localized;
				std::string_view text = token_text;
				const std::string_view point = std::localeconv()->decimal_point;
				if (point != ".")
				{
					if (const auto dot = text.find('.'); dot != text.npos)
					{
						localized = token_text;
						localized.replace(dot, 1, point);
						text = localized;
					}
				}

				const int saved_errno = errno;
				char* end;
				const auto value = std::strtold(text.data(), &end);
				errno = saved_errno;
				if (end != text.data() + text.size() - 1) // Stop before the L or l suffix.
					lexError("Invalid floating-point literal");
				// ERANGE also covers valid subnormals and underflow to zero.
				if (!std::isfinite(value)) lexError("Floating-point literal out of range");
				return value;
			}
#endif
			T value;
			const auto end = digits.data() + digits.size();
			const auto result = std::from_chars(digits.data(), end, value, format);
			if (result.ptr != end || result.ec == std::errc::invalid_argument)
				lexError("Invalid floating-point literal");
			if (result.ec == std::errc::result_out_of_range)
			{
				if (!floatUnderflow(digits, format))
					lexError("Floating-point literal out of range");
				value = T{};
			}
			return value;
		}

		void recognizeNum(bool dot = false)
		{
			int base = 10;
			std::size_t prefix = 0;
			bool have_digit = false;
			if (!dot && stream.peek() == '0')
			{
				token_text.push_back(stream.get());
				have_digit = true;
				switch (stream.peek())
				{
				case 'x': case 'X': base = 16; break;
				case 'b': case 'B': base = 2; break;
				}
				if (base != 10)
				{
					token_text.push_back(stream.get());
					prefix = 2;
					have_digit = false;
				}
			}

			if (base == 2)
				have_digit = consumeDigits<BIN>();
			else if (base == 16)
				have_digit = consumeDigits<HEX>();
			else
				have_digit = consumeDigits<DEC>(have_digit);
			if (base != 2 && !dot && stream.peek() == '.')
			{
				dot = true;
				token_text.push_back(stream.get());
				have_digit = (base == 16 ? consumeDigits<HEX>() : consumeDigits<DEC>()) || have_digit;
			}
			if (!have_digit) lexError("Expected digits in numeric literal");

			const int next = stream.peek();
			const bool exponent = base == 16 ? next == 'p' || next == 'P'
				: base == 10 && (next == 'e' || next == 'E');
			if (exponent)
			{
				token_text.push_back(stream.get());
				if (stream.peek() == '-' || stream.peek() == '+')
					token_text.push_back(stream.get());
				if (!consumeDigits<DEC>()) lexError("Expected decimal exponent digits");
			}
			const auto suffix_start = token_text.size();
			while (identifierSet()) token_text.push_back(stream.get());
			const int following = stream.peek();
			// A dot, a digit separator, or an exponent sign can continue a C++
			// preprocessing-number even if it cannot continue a valid literal.
			if (following == '.' || following == '\'' ||
				(base == 16 && !exponent && token_text.size() == suffix_start &&
					(token_text.ends_with('e') || token_text.ends_with('E')) &&
					(following == '+' || following == '-')))
				lexError("Invalid numeric literal");
			const std::string_view spelling = token_text;
			const auto digits = spelling.substr(prefix, suffix_start - prefix);
			const auto suffix = spelling.substr(suffix_start);
			if (dot || exponent)
			{
				if (base == 16 && !exponent) lexError("Hexadecimal float requires a binary exponent");
				const auto format = base == 16 ? std::chars_format::hex : std::chars_format::general;
				if (suffix == "f" || suffix == "F") number = readFloat<float>(digits, format);
				else if (suffix == "l" || suffix == "L") number = readFloat<long double>(digits, format);
				else if (suffix.empty()) number = readFloat<double>(digits, format);
				else lexError("Invalid floating-point literal suffix");
				current_token = Token::FLOAT;
			}
			else
			{
				if (base == 10 && digits.starts_with('0')) base = 8;
				readInteger(digits, suffix, base);
			}
		}

		bool discardInput()
		{
			stream = {};
			file_name.clear();
			token_start = {};
			current_token = Token::END;
			token_text.clear();
			return false;
		}

		bool startInput(std::string source, std::string filename)
		{
			stream.reset(std::move(source));
			file_name = std::move(filename);
			try
			{
				next();
				return true;
			}
			catch (const ParseError&)
			{
				discardInput();
				throw;
			}
		}

	public:
		Lexer() = default;

		Lexer(const std::string& str, bool is_file = true)
		{
			if (!(is_file ? loadFile(str) : loadSource(str)))
				throw ParseError(is_file ? str : "string", 1, 1, is_file ? "Cannot open file" : "Empty source");
		}

		[[nodiscard]] bool loadFile(const std::string& file)
		{
			std::ifstream input(file, std::ios::binary);
			if (!input) return discardInput();

			std::string source;
			for (char buffer[8192]; input;)
			{
				input.read(buffer, sizeof buffer);
				source.append(buffer, static_cast<std::size_t>(input.gcount()));
			}
			if (input.bad() || !input.eof()) return discardInput();
			return startInput(std::move(source), file);
		}

		[[nodiscard]] bool loadSource(const std::string& source)
		{
			if (source.empty()) return discardInput();
			return startInput(source, "string");
		}

		Token next()
		{
			token_text.clear();
			current_token = Token::END;
			const int ch = skipTrivia();
			token_start = stream.location();
			if (startsString(ch))
			{
				recognizeMultiString(ch);
				return current_token = Token::STR;
			}

			switch (ch)
			{
			case ':':
				stream.get();
				if (stream.peek() != ':') lexError("Current symbol not support!");
				stream.get();
				return current_token = Token::SCOPE;
			case '+':
				stream.get();
				if (stream.peek() == '+') lexError("Token ++ is not support!");
				return current_token = Token::ADD;
			case '-':
				stream.get();
				if (stream.peek() == '-') lexError("Token -- is not support!");
				return current_token = Token::SUB;
			case '.':
				token_text.push_back(stream.get());
				if (decimalSet())
				{
					recognizeNum(true);
					return current_token;
				}
				return current_token = Token::DOT;
			case '\'':
				recognizeCharacter();
				return current_token = Token::INT;
			case '{':
			case '}':
			case '[':
			case ']':
			case '(':
			case ')':
			case '<':
			case '=':
			case '>':
			case ',':
			case ';':
			case '*':
			case '/':
			case '%':
				return current_token = static_cast<Token>(stream.get());
			case '~':
			case '!':
			case '&':
			case '|':
			case '^':
			case '?':
				lexError("Current symbol not support!");
			case eof:
				return current_token;
			default:
				if (identifierStart(ch))
					recognizeID();
				else if (decimalSet())
					recognizeNum();
				else
				{
					const auto byte = static_cast<char>(ch);
					lexError("Undefined symbol: " + detail::tokenPreview({&byte, 1}));
				}
				return current_token;
			}
		}

		ArithmeticT getNumber()
		{
			if (current_token == Token::INT || current_token == Token::FLOAT)
				return number;

			syntaxError("Get float value of a not number token");
		}

		Token match(Token t)
		{
			if (current_token == t)
				return next();
			else
				syntaxError(std::string("Expected token ") + tokenToString(t));
		}

		void matchID(const char* id)
		{
			if (current_token == Token::ID && token_text == id)
				next();
			else
				syntaxError(std::string("Expected identify ") + id);
		}

		bool option(Token t)
		{
			if (current_token == t)
			{
				next();
				return true;
			}

			return false;
		}

		Token getToken()
		{
			return current_token;
		}

		const std::string& getTokenText()
		{
			return token_text;
		}

		const std::string& currentFilename()
		{
			return file_name;
		}

		size_t getLineNum() const { return token_start.line; }
		size_t getColumnNum() const { return token_start.column; }

		explicit operator bool() const
		{
			return current_token != Token::END;
		}

		void setDiagnosticStringPreview(bool enabled) { preview_strings = enabled; }

		[[noreturn]] void syntaxError(const std::string& info)
		{
			std::string token_desc = tokenToString(current_token);
			if (current_token == Token::STR)
			{
				token_desc += " of " + std::to_string(token_text.size()) + " bytes";
				if (preview_strings) token_desc += " preview: " + detail::tokenPreview(token_text);
			}
			else if (current_token == Token::ID || current_token == Token::INT || current_token == Token::FLOAT)
				token_desc += " " + detail::tokenPreview(token_text);

			throw ParseError(file_name, getLineNum(), getColumnNum(),
				"Syntax error: " + info + " (current token is " + token_desc + ")");
		}

		[[noreturn]] void lexError(const std::string& info)
		{
			throw ParseError(file_name, getLineNum(), getColumnNum(), "Lexical error: " + info);
		}

		static std::string tokenToString(Token t)
		{
			static const std::map<Token, std::string> reflex =
			{
				{Token::SCOPE,"::"},
				{Token::INT,  "integer number"},
				{Token::FLOAT,"float number"},
				{Token::STR,"string"},
				{Token::ID,"identify"},
				{Token::BIT_L_SHIFT,"<<"},
				{Token::LOG_AND,"&&"},
				{Token::LOG_OR,"||"},
				{Token::END,"EOF"},
			};

			auto iter = reflex.find(t);
			if (iter != reflex.end())
				return iter->second;
			else
				return std::string(1, static_cast<char>(t));
		}

	private:
		std::string file_name;
		Cursor stream;
		Location token_start;

		Token current_token = Token::END;
		bool preview_strings = false;
		std::string token_text;
		ArithmeticT number{ 0 };
	};

	template<> struct Lexer::CharacterSetInfo<Lexer::BIN>
	{
		constexpr static const char* info = "Expected a binary number";
		constexpr static bool (Lexer::* isInSet)() = &Lexer::binarySet;
	};

	template<> struct Lexer::CharacterSetInfo<Lexer::DEC>
	{
		constexpr static const char* info = "Expected a decimal number";
		constexpr static bool (Lexer::* isInSet)() = &Lexer::decimalSet;
	};

	template<> struct Lexer::CharacterSetInfo<Lexer::HEX>
	{
		constexpr static const char* info = "Expected a hexadecimal number";
		constexpr static bool (Lexer::* isInSet)() = &Lexer::hexadecimalSet;
	};
} /* namespace: ezcfg */
