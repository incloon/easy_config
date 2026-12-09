/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <iostream>
#include <fstream>
#include <sstream>
#include <charconv>
#include <string_view>
#include <limits>
#include <string>
#include <memory>
#include <map>

#include <token_info.hpp>
#include <error.hpp>
#include <arithmetic_type.hpp>

#define RAW_STRING_BEGIN '\2'

namespace ezcfg
{
	class Lexer
	{
		class FilterStream
		{
			class FormatFilterStream
			{
			public:
				FormatFilterStream(size_t& line, size_t& column, const std::unique_ptr<std::istream>& stream)
					: current_character{ 0 }
					, line{ line }
					, column{ column }
					, stream{ stream }
				{}

				char get()
				{
					char temp = current_character;
					while (true)
						switch (current_character = static_cast<char>(stream->get()))
						{
						case '\\':
							switch (stream->peek())
							{
							case '\r':
								stream->get();
								if (stream->peek() != '\n')
								{
									stream->unget();
									return temp;
								}
							case '\n':
								stream->get();
								++line;
								column = 1;
								break;
							case static_cast<char>(std::ifstream::traits_type::eof()):
								current_character = '\n';
								return temp;
							default:
								return temp;
							}
							break;
                        case static_cast<char>(std::ifstream::traits_type::eof()):
                            if (temp == '\n' || temp == static_cast<char>(std::ifstream::traits_type::eof()))
                                current_character = static_cast<char>(std::ifstream::traits_type::eof());
                            else
                                current_character = '\n';
                            return temp;
						case '\r':
							if (stream->peek() == '\n')
								stream->get();
							current_character = '\n';
							[[fallthrough]];
						case '\n':
							++line;
							column = 0;
							return temp;
						default:
							++column;
							return temp;
						}
				}

				char peek() const
				{ return current_character; }
				size_t getLineNum() const { return line; }
				size_t getColumnNum() const { return column; }

			private:
				char current_character;
				size_t& line;
				size_t& column;
				const std::unique_ptr<std::istream>& stream;
			};

			class CommentFilterStream
			{
			public:
				CommentFilterStream(const std::string& file_name, FormatFilterStream& stream)
					: current_character{ 0 }
					, file_name{ file_name }
					, stream{ stream }
				{}

				char get(bool literal = false)
				{
					char temp = current_character;
					if (literal)
					{
						current_character = stream.get();
						return temp;
					}
					while (true)
						switch (current_character = stream.get())
						{
						case '/':
							switch (stream.peek())
							{
							case '/':
								while (stream.get() != '\n');
                                    current_character = ' ';
								return temp;
							case '*':
								stream.get();
								while (true)
									switch (stream.get())
									{
									case '*':
										if (stream.peek() == '/')
										{
											stream.get();
                                            current_character = ' ';
											return temp;
										}
										break;
									case static_cast<char>(std::ifstream::traits_type::eof()):
										throw ParseError(file_name, stream.getLineNum(), stream.getColumnNum(), "Multiline comment error");
									default:
										break;
									}
							default:
								break;
							}
							return temp;
						case 'R':	//very very special! pay attention!
							if (stream.peek() == '"')
                                current_character = RAW_STRING_BEGIN;
						default:
							return temp;
						}
				}

				char peek() const
				{ return current_character; }
				size_t getLineNum() const { return stream.getLineNum(); }
				size_t getColumnNum() const { return stream.getColumnNum(); }

			private:
				char current_character;
				const std::string& file_name;
				FormatFilterStream& stream;
			};

		public:
			FilterStream(const std::string& file_name)
				: line{ 1 }
				, column{ 0 }
				, file_name{ file_name }
				, base_stream{ nullptr }
				, format_filter_stream{ line, column, base_stream }
				, comment_filter_stream{ file_name, format_filter_stream }
			{}

			bool loadFile()
			{
				auto ifs_ptr = std::unique_ptr<std::ifstream>{ new std::ifstream(file_name) };
				if (!ifs_ptr->is_open())
					return false;
				base_stream = std::move(ifs_ptr);
				line = 1;
				column = 0;
				format_filter_stream.get();
				comment_filter_stream.get();
				return true;
			}

			bool loadSource(const std::string& source)
			{
				if (source.empty())
					return false;

				base_stream.reset(new std::stringstream(source));
				line = 1;
				column = 0;
				format_filter_stream.get();
				comment_filter_stream.get();
				return true;
			}

			inline char get(bool literal = false)
			{ return comment_filter_stream.get(literal); }

			inline char peek()
			{ return comment_filter_stream.peek(); }

			int getRaw()
			{
				const int ch = base_stream->get();
				if (ch == '\r' && base_stream->peek() == '\n') base_stream->get();
				if (ch == '\r' || ch == '\n')
				{
					++line;
					column = 0;
					return '\n';
				}
				if (ch != std::istream::traits_type::eof()) ++column;
				return ch;
			}

			int peekRaw()
			{ return base_stream->peek(); }

			inline void recover()
			{
				format_filter_stream.get();
				comment_filter_stream.get();
			}

			inline size_t getLineNum() const
			{ return line; }
			inline size_t getColumnNum() const
			{ return column; }

			explicit operator bool() const
			{ return base_stream && comment_filter_stream.peek() != static_cast<char>(std::ifstream::traits_type::eof()); }

		private:
			size_t line;
			size_t column;
			const std::string& file_name;
			std::unique_ptr<std::istream> base_stream;
			FormatFilterStream format_filter_stream;
			CommentFilterStream comment_filter_stream;
		};

		enum CharacterSetName
		{
			BIN,
			DEC,
			HEX
		};

		inline bool binarySet()
		{ return stream.peek() == '0' || stream.peek() == '1'; }

		inline bool octalSet()
		{ return stream.peek() >= '0' && stream.peek() <= '7'; }

		inline bool decimalSet()
		{ return stream.peek() >= '0' && stream.peek() <= '9'; }

		inline bool hexadecimalSet()
		{ return stream.peek() >= 'a' && stream.peek() <= 'f' || stream.peek() >= 'A' && stream.peek() <= 'F' || stream.peek() >= '0' && stream.peek() <= '9'; }

		inline bool identifierSet()
		{ return stream.peek() >= 'a' && stream.peek() <= 'z' || stream.peek() >= 'A' && stream.peek() <= 'Z' || stream.peek() >= '0' && stream.peek() <= '9' || stream.peek() == '_'; }

		inline bool dcharSet()
		{
			const auto ch = stream.peekRaw();
			return ch > ' ' && ch != '(' && ch != ')' && ch != '\\';
		}


		template<CharacterSetName name> struct CharacterSetInfo;

		template<CharacterSetName set_name>
		void recognizeCS(std::string& seq, bool literal = false)
		{
			if ((this->*CharacterSetInfo<set_name>::isInSet)())
				do seq.push_back(stream.get(literal));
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
			const auto next = [&] { return stream.get(true); };
			if (next() != '\\')
				lexError("Expected the character \\");
			switch (stream.peek())
			{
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
				recognizeCS<HEX>(result, true);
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
				return next();
			}
		}


		void recognizeCharacter()
		{
			if (stream.get(true) != '\'')
				lexError("Expected the character '");
			switch (stream.peek())
			{
			case '\'':
				lexError("Void character");
			case '\n':
				lexError("Received \\n between ''");
			case static_cast<char>(std::ifstream::traits_type::eof()):
				lexError("Expected the character '");
			case '\\':
				number = escapeSequences();
				break;
			default:
				number = stream.get(true);
				break;
			}
			if (stream.get() != '\'')
				lexError("Expected the character '");
		}

		void recognizeRawString()
		{
			if (stream.peek() != RAW_STRING_BEGIN)
				lexError("Expected the character R\"");

			std::string delimiter;
			while (dcharSet())
			{
				if (delimiter.size() == 16) lexError("Raw string delimiter is too long");
				delimiter.push_back(static_cast<char>(stream.getRaw()));
			}
			if (stream.getRaw() != '(')
				lexError("Expected the character ( in raw string");
			while (true)
			{
				const int ch = stream.getRaw();
				if (ch == std::istream::traits_type::eof()) lexError("Unterminated raw string");
				if (ch == ')')
				{
					std::size_t matched = 0;
					while (matched < delimiter.size() && stream.peekRaw() == static_cast<unsigned char>(delimiter[matched]))
					{
						stream.getRaw();
						++matched;
					}
					if (matched == delimiter.size() && stream.peekRaw() == '"')
					{
						stream.getRaw();
						stream.recover();
						return;
					}
					token_text += ')';
					token_text.append(delimiter.data(), matched);
				}
				else token_text.push_back(static_cast<char>(ch));
			}
		}

		void recognizeSingleString()
		{
			if (stream.get(true) != '"')
				lexError("Expected the character \"");

			while (true)
			{
				switch (stream.peek())
				{
				case '"':
					stream.get();
					return;
				case '\n':
					lexError(R"(Received \n between "")");
				case static_cast<char>(std::ifstream::traits_type::eof()):
					lexError("Expected the character \"");
				case '\\':
					token_text.push_back(escapeSequences());
					break;
				default:
					token_text.push_back(stream.get(true));
					break;
				}
			}
		}

		void recognizeMultiString()
		{
			if (stream.peek() != '"' && stream.peek() != RAW_STRING_BEGIN)
				lexError("Expected the character \"");
			while (true)
				switch (stream.peek())
				{
				case RAW_STRING_BEGIN:
					recognizeRawString();
					break;
				case '"':
					recognizeSingleString();
					break;
				case '\t':
				case '\v':
				case '\f':
				case '\n':
				case ' ':
					stream.get();
					break;
				default:
					return;
				}
		}

		void recognizeID()
		{
			if (stream.peek() >= 'a' && stream.peek() <= 'z' || stream.peek() >= 'A' && stream.peek() <= 'Z' || stream.peek() == '_')
				do token_text.push_back(stream.get());
				while (identifierSet());
			else
				lexError("Expected a identity");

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

		template<class T>
		void readFloat(std::string_view digits, std::chars_format format)
		{
			T value;
			const auto end = digits.data() + digits.size();
			const auto result = std::from_chars(digits.data(), end, value, format);
			if (result.ec == std::errc::result_out_of_range) lexError("Floating-point literal out of range");
			if (result.ec != std::errc{} || result.ptr != end) lexError("Invalid floating-point literal");
			number = value;
			current_token = Token::FLOAT;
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

			const char next = stream.peek();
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
			const std::string_view spelling = token_text;
			const auto digits = spelling.substr(prefix, suffix_start - prefix);
			const auto suffix = spelling.substr(suffix_start);
			if (dot || exponent)
			{
				if (base == 16 && !exponent) lexError("Hexadecimal float requires a binary exponent");
				const auto format = base == 16 ? std::chars_format::hex : std::chars_format::general;
				if (suffix == "f" || suffix == "F") readFloat<float>(digits, format);
				else if (suffix == "l" || suffix == "L") readFloat<long double>(digits, format);
				else if (suffix.empty()) readFloat<double>(digits, format);
				else lexError("Invalid floating-point literal suffix");
			}
			else
			{
				if (base == 10 && digits.starts_with('0')) base = 8;
				readInteger(digits, suffix, base);
			}
		}

	public:
		Lexer()
			: file_name{}
			, stream{ file_name }
			, current_token{ Token::END }
			, token_text{}
			, number{ 0 }
		{};

		Lexer(const std::string& str, bool is_file = true)
			: file_name{ is_file ? str : "string" }
			, stream{ file_name }
			, current_token{ Token::END }
			, token_text{}
			, number{ 0 }
		{
			const bool ok = is_file ? stream.loadFile() : stream.loadSource(str);
			if (!ok)
				throw ParseError(file_name, 1, 1, is_file ? "Cannot open file" : "Empty source");
			next();
		}

		bool loadFile(const std::string& file)
		{
			file_name = file;
			if (!stream.loadFile())
				return false;
			next();
			return true;
		}

		bool loadSource(const std::string& source)
		{
			if (!stream.loadSource(source))
				return false;
			file_name = "string";
			next();
			return true;
		}

		Token next()
		{
			token_text.clear();
			while (true)
			{
				switch (stream.peek())
				{
				case ':':    //  : ::
					stream.get();
					if (stream.peek() == ':')
					{
						stream.get();
						return current_token = Token::SCOPE;
					}
					else
					{
						lexError("Current symbol not support!");
						return current_token = Token::COLON;
					}
				case '+':    //  + (++)
					stream.get();
					if (stream.peek() == '+')
					{
						lexError("Token ++ is not support!");
						stream.get();
						return current_token = Token::INC;
					}
					else
						return current_token = Token::ADD;
				case '-':    //  - (--)
					stream.get();
					if (stream.peek() == '-')
					{
						lexError("Token -- is not support!");
						stream.get();
						return current_token = Token::DEC;
					}
					else
						return current_token = Token::SUB;
				case '.':
					token_text.push_back(stream.get());
					if (decimalSet())
					{
						recognizeNum(true);
						return current_token = Token::FLOAT;
					}
					else
						return current_token = Token::DOT;

				case '\'':
                    recognizeCharacter();
					return current_token = Token::INT;

				case RAW_STRING_BEGIN:
				case '"':
					recognizeMultiString();
					return current_token = Token::STR;

				case '#':
					while (stream.get() != '\n');
					break;
				case '{':
				case '}':
				case '[':
				case ']':
				case '(':
				case ')':
				case '<':    //  < <<
				case '=':    //  = (==)
				case '>':
				case ',':
				case ';':
				case '*':
				case '/':
				case '%':
					return current_token = static_cast<Token>(stream.get());

				case '~':
				case '!':
				case '&':    //  & (&&)
				case '|':    //  | (||)
				case '^':
				case '?':
					lexError("Current symbol not support!");

				case ' ':
				case '\t':
				case '\v':
				case '\f':
				case '\n':
					stream.get();
					break;

				case static_cast<char>(std::ifstream::traits_type::eof()):
					return current_token = Token::END;

				default:
					if ((stream.peek() >= 'a' && stream.peek() <= 'z') || (stream.peek() >= 'A' && stream.peek() <= 'Z') || (stream.peek() == '_'))
					{
						recognizeID();
						return current_token;
					}

					if (decimalSet())
					{
						recognizeNum();
						return current_token;
					}

					lexError(std::string("Undefined symbol : ") + stream.peek());

					break;
				}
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

		size_t getLineNum() const { return stream.getLineNum(); }
		size_t getColumnNum() const { return stream.getColumnNum(); }
		
		explicit operator bool() const
		{
			return static_cast<bool>(stream);
		}

		[[noreturn]] void syntaxError(const std::string& info)
		{
			std::string token_desc = tokenToString(current_token);
			switch (current_token)
			{
			case Token::INT:
			case Token::FLOAT:
				throw ParseError(file_name, stream.getLineNum(), stream.getColumnNum(),
					"Syntax error: " + info + " (current token is " + token_desc + " " + token_text + ")");
			case Token::ID:
			case Token::STR:
				throw ParseError(file_name, stream.getLineNum(), stream.getColumnNum(),
					"Syntax error: " + info + " (current token is " + token_desc + " value is " + token_text + ")");
			default:
				throw ParseError(file_name, stream.getLineNum(), stream.getColumnNum(),
					"Syntax error: " + info + " (current token is " + token_desc + ")");
			}
		}

		[[noreturn]] void lexError(const std::string& info)
		{
			throw ParseError(file_name, stream.getLineNum(), stream.getColumnNum(), "Lexical error: " + info);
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
		FilterStream stream;

		Token current_token;
		std::string token_text;
		ArithmeticT number;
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

#undef RAW_STRING_BEGIN
