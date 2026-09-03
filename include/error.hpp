/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <stdexcept>
#include <string>

namespace ezcfg
{
	class ParseError : public std::runtime_error
	{
	public:
		ParseError(std::string file, size_t line, size_t column, std::string message)
			: std::runtime_error(file + ":" + std::to_string(line) + ":" + std::to_string(column) + ": error: " + message)
			, file_name{ std::move(file) }
			, line_num{ line }
			, column_num{ column }
			, msg{ std::move(message) }
		{}

		const std::string& file() const noexcept { return file_name; }
		size_t line() const noexcept { return line_num; }
		size_t column() const noexcept { return column_num; }
		const std::string& message() const noexcept { return msg; }

	private:
		std::string file_name;
		size_t line_num;
		size_t column_num;
		std::string msg;
	};
} /* namespace: ezcfg */
