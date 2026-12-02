#include "GearboundCore/SharedJson.h"

#include <charconv>
#include <cstdlib>

namespace gearbound::core
{
	namespace
	{
		const JsonValue& EmptyJsonValue()
		{
			static const JsonValue empty;
			return empty;
		}

		const std::vector<JsonValue>& EmptyJsonArray()
		{
			static const std::vector<JsonValue> empty;
			return empty;
		}

		class JsonParser
		{
		public:
			explicit JsonParser(std::string_view inText) : text(inText) {}

			bool AtEnd() const { return index >= text.size(); }

			bool Fail(const std::string& message)
			{
				if (failure.empty()) failure = message + " at offset " + std::to_string(index) + ".";
				return false;
			}

			void SkipWhitespace()
			{
				while (!AtEnd() && (text[index] == ' ' || text[index] == '\t' || text[index] == '\n' || text[index] == '\r')) ++index;
			}

			bool ReadValue(JsonValue& out, int depth)
			{
				if (depth > 256) return Fail("JSON is nested too deeply");
				SkipWhitespace();
				if (AtEnd()) return Fail("Unexpected end of JSON");
				switch (text[index])
				{
				case '{': return ReadObject(out, depth);
				case '[': return ReadArray(out, depth);
				case '"': out.type = JsonValue::Type::String; return ReadString(out.string);
				case 't': out.type = JsonValue::Type::Bool; out.boolean = true; return Expect("true");
				case 'f': out.type = JsonValue::Type::Bool; out.boolean = false; return Expect("false");
				case 'n': out.type = JsonValue::Type::Null; return Expect("null");
				default: return ReadNumber(out);
				}
			}

			std::string failure;

		private:
			bool Expect(std::string_view literal)
			{
				if (text.substr(index, literal.size()) != literal) return Fail("Expected '" + std::string(literal) + "'");
				index += literal.size();
				return true;
			}

			bool ReadObject(JsonValue& out, int depth)
			{
				out.type = JsonValue::Type::Object;
				++index;
				SkipWhitespace();
				if (!AtEnd() && text[index] == '}') { ++index; return true; }
				while (true)
				{
					SkipWhitespace();
					if (AtEnd() || text[index] != '"') return Fail("Expected object key");
					std::string key;
					if (!ReadString(key)) return false;
					SkipWhitespace();
					if (AtEnd() || text[index] != ':') return Fail("Expected ':'");
					++index;
					if (out.Has(key)) return Fail("Duplicate key '" + key + "'");
					JsonValue value;
					if (!ReadValue(value, depth + 1)) return false;
					out.members.emplace_back(std::move(key), std::move(value));
					SkipWhitespace();
					if (AtEnd()) return Fail("Unterminated object");
					if (text[index] == ',') { ++index; continue; }
					if (text[index] == '}') { ++index; return true; }
					return Fail("Expected ',' or '}'");
				}
			}

			bool ReadArray(JsonValue& out, int depth)
			{
				out.type = JsonValue::Type::Array;
				++index;
				SkipWhitespace();
				if (!AtEnd() && text[index] == ']') { ++index; return true; }
				while (true)
				{
					JsonValue value;
					if (!ReadValue(value, depth + 1)) return false;
					out.items.push_back(std::move(value));
					SkipWhitespace();
					if (AtEnd()) return Fail("Unterminated array");
					if (text[index] == ',') { ++index; continue; }
					if (text[index] == ']') { ++index; return true; }
					return Fail("Expected ',' or ']'");
				}
			}

			static void AppendUtf8(std::string& out, uint32_t codePoint)
			{
				if (codePoint < 0x80) out.push_back(static_cast<char>(codePoint));
				else if (codePoint < 0x800)
				{
					out.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
					out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
				}
				else
				{
					out.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
					out.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
					out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
				}
			}

			bool ReadString(std::string& out)
			{
				++index;
				while (true)
				{
					if (AtEnd()) return Fail("Unterminated string");
					const char c = text[index++];
					if (c == '"') return true;
					if (c != '\\') { out.push_back(c); continue; }
					if (AtEnd()) return Fail("Unterminated escape");
					const char escape = text[index++];
					switch (escape)
					{
					case '"': out.push_back('"'); break;
					case '\\': out.push_back('\\'); break;
					case '/': out.push_back('/'); break;
					case 'b': out.push_back('\b'); break;
					case 'f': out.push_back('\f'); break;
					case 'n': out.push_back('\n'); break;
					case 'r': out.push_back('\r'); break;
					case 't': out.push_back('\t'); break;
					case 'u':
					{
						if (index + 4 > text.size()) return Fail("Bad unicode escape");
						uint32_t codePoint = 0;
						const auto hex = text.substr(index, 4);
						const auto parsed = std::from_chars(hex.data(), hex.data() + hex.size(), codePoint, 16);
						if (parsed.ec != std::errc() || parsed.ptr != hex.data() + hex.size()) return Fail("Bad unicode escape");
						AppendUtf8(out, codePoint);
						index += 4;
						break;
					}
					default: return Fail("Unknown escape");
					}
				}
			}

			static bool IsDigit(char c) { return c >= '0' && c <= '9'; }

			bool ReadNumber(JsonValue& out)
			{
				const size_t start = index;
				if (text[index] == '-') ++index;
				while (!AtEnd() && IsDigit(text[index])) ++index;
				bool isInteger = true;
				if (!AtEnd() && text[index] == '.')
				{
					isInteger = false;
					++index;
					while (!AtEnd() && IsDigit(text[index])) ++index;
				}
				if (!AtEnd() && (text[index] == 'e' || text[index] == 'E'))
				{
					isInteger = false;
					++index;
					if (!AtEnd() && (text[index] == '+' || text[index] == '-')) ++index;
					while (!AtEnd() && IsDigit(text[index])) ++index;
				}
				const std::string_view token = text.substr(start, index - start);
				if (token.empty() || token == "-") return Fail("Invalid value");
				if (isInteger)
				{
					int64_t whole = 0;
					const auto parsed = std::from_chars(token.data(), token.data() + token.size(), whole);
					if (parsed.ec == std::errc() && parsed.ptr == token.data() + token.size())
					{
						out.type = JsonValue::Type::Integer;
						out.integer = whole;
						return true;
					}
				}
				const std::string copy(token);
				char* end = nullptr;
				const double value = std::strtod(copy.c_str(), &end);
				if (end != copy.c_str() + copy.size()) return Fail("Invalid number");
				out.type = JsonValue::Type::Number;
				out.number = value;
				return true;
			}

			std::string_view text;
			size_t index = 0;
		};
	}

	const JsonValue* JsonValue::Find(std::string_view key) const
	{
		if (type != Type::Object) return nullptr;
		for (const auto& member : members)
			if (member.first == key) return &member.second;
		return nullptr;
	}

	bool ParseJson(std::string_view text, JsonValue& out, std::string& error)
	{
		JsonParser parser(text);
		JsonValue value;
		if (!parser.ReadValue(value, 0))
		{
			error = parser.failure;
			return false;
		}
		parser.SkipWhitespace();
		if (!parser.AtEnd())
		{
			parser.Fail("Unexpected trailing content");
			error = parser.failure;
			return false;
		}
		out = std::move(value);
		error.clear();
		return true;
	}

	namespace
	{
		void WriteJsonString(std::string& out, const std::string& text)
		{
			static const char* const hex = "0123456789abcdef";
			out.push_back('"');
			for (const char c : text)
			{
				if (c == '"') out += "\\\"";
				else if (c == '\\') out += "\\\\";
				else if (static_cast<unsigned char>(c) < 0x20)
				{
					out += "\\u00";
					out.push_back(hex[(c >> 4) & 0xF]);
					out.push_back(hex[c & 0xF]);
				}
				else out.push_back(c);
			}
			out.push_back('"');
		}

		void WriteJsonValue(std::string& out, const JsonValue& value)
		{
			switch (value.type)
			{
			case JsonValue::Type::Null: out += "null"; return;
			case JsonValue::Type::Bool: out += value.boolean ? "true" : "false"; return;
			case JsonValue::Type::Integer: out += std::to_string(value.integer); return;
			case JsonValue::Type::Number:
			{
				char buffer[64];
				const auto written = std::to_chars(buffer, buffer + sizeof(buffer), value.number);
				out.append(buffer, written.ptr);
				return;
			}
			case JsonValue::Type::String: WriteJsonString(out, value.string); return;
			case JsonValue::Type::Array:
				out.push_back('[');
				for (size_t i = 0; i < value.items.size(); ++i)
				{
					if (i > 0) out.push_back(',');
					WriteJsonValue(out, value.items[i]);
				}
				out.push_back(']');
				return;
			case JsonValue::Type::Object:
				out.push_back('{');
				for (size_t i = 0; i < value.members.size(); ++i)
				{
					if (i > 0) out.push_back(',');
					WriteJsonString(out, value.members[i].first);
					out.push_back(':');
					WriteJsonValue(out, value.members[i].second);
				}
				out.push_back('}');
				return;
			}
		}
	}

	std::string WriteJson(const JsonValue& value)
	{
		std::string out;
		WriteJsonValue(out, value);
		return out;
	}

	bool JsonEquals(const JsonValue& a, const JsonValue& b)
	{
		if (a.type != b.type) return false;
		switch (a.type)
		{
		case JsonValue::Type::Null: return true;
		case JsonValue::Type::Bool: return a.boolean == b.boolean;
		case JsonValue::Type::Integer: return a.integer == b.integer;
		case JsonValue::Type::Number: return a.number == b.number;
		case JsonValue::Type::String: return a.string == b.string;
		case JsonValue::Type::Array:
			if (a.items.size() != b.items.size()) return false;
			for (size_t i = 0; i < a.items.size(); ++i)
				if (!JsonEquals(a.items[i], b.items[i])) return false;
			return true;
		case JsonValue::Type::Object:
			if (a.members.size() != b.members.size()) return false;
			for (const auto& member : a.members)
			{
				const JsonValue* other = b.Find(member.first);
				if (other == nullptr || !JsonEquals(member.second, *other)) return false;
			}
			return true;
		}
		return false;
	}

	void JsonReader::Fail(std::string message)
	{
		if (error.empty()) error = std::move(message);
	}

	int64_t JsonReader::Long(const JsonValue& obj, std::string_view key)
	{
		const JsonValue* value = obj.Find(key);
		if (value == nullptr || value->type != JsonValue::Type::Integer)
		{
			Fail("'" + std::string(key) + "' must be an integer.");
			return 0;
		}
		return value->integer;
	}

	int JsonReader::Int(const JsonValue& obj, std::string_view key)
	{
		const int64_t number = Long(obj, key);
		if (number < INT32_MIN || number > INT32_MAX)
		{
			Fail("'" + std::string(key) + "' is out of range.");
			return 0;
		}
		return static_cast<int>(number);
	}

	std::string JsonReader::Str(const JsonValue& obj, std::string_view key)
	{
		const JsonValue* value = obj.Find(key);
		if (value == nullptr || value->type != JsonValue::Type::String)
		{
			Fail("'" + std::string(key) + "' must be a string.");
			return {};
		}
		return value->string;
	}

	bool JsonReader::Bool(const JsonValue& obj, std::string_view key, bool fallback)
	{
		const JsonValue* value = obj.Find(key);
		return value != nullptr && value->type == JsonValue::Type::Bool ? value->boolean : fallback;
	}

	const JsonValue& JsonReader::Obj(const JsonValue& value, std::string_view where)
	{
		if (!value.IsObject())
		{
			Fail(std::string(where) + ": expected an object.");
			return EmptyJsonValue();
		}
		return value;
	}

	const JsonValue& JsonReader::Obj(const JsonValue& obj, std::string_view key, std::string_view where)
	{
		const JsonValue* value = obj.Find(key);
		if (value == nullptr)
		{
			Fail(std::string(where) + ": expected an object.");
			return EmptyJsonValue();
		}
		return Obj(*value, where);
	}

	const std::vector<JsonValue>& JsonReader::Arr(const JsonValue& obj, std::string_view key)
	{
		const JsonValue* value = obj.Find(key);
		if (value == nullptr || !value->IsArray())
		{
			Fail("'" + std::string(key) + "' must be an array.");
			return EmptyJsonArray();
		}
		return value->items;
	}
}
