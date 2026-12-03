// Strict JSON reader for shared game data, ported from unity/Assets/Game/Core/SharedJson.cs.
// Pure C++ with no Unreal headers, so the deterministic core stays engine-independent.
#pragma once

#include "GearboundCore/Export.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gearbound::core
{
	/// A parsed JSON value. Integers stay int64; other numbers are double.
	/// Object members keep their source order; duplicate keys are rejected while parsing.
	struct GEARBOUNDCORE_API JsonValue
	{
		enum class Type { Null, Bool, Integer, Number, String, Array, Object };

		Type type = Type::Null;
		bool boolean = false;
		int64_t integer = 0;
		double number = 0.0;
		std::string string;
		std::vector<JsonValue> items;
		std::vector<std::pair<std::string, JsonValue>> members;

		static JsonValue Null() { return {}; }
		static JsonValue Boolean(bool value) { JsonValue v; v.type = Type::Bool; v.boolean = value; return v; }
		static JsonValue Int(int64_t value) { JsonValue v; v.type = Type::Integer; v.integer = value; return v; }
		static JsonValue Str(std::string value) { JsonValue v; v.type = Type::String; v.string = std::move(value); return v; }
		static JsonValue MakeArray() { JsonValue v; v.type = Type::Array; return v; }
		static JsonValue MakeObject() { JsonValue v; v.type = Type::Object; return v; }
		/// Appends an object member; the caller keeps keys unique.
		JsonValue& Set(std::string key, JsonValue value) { members.emplace_back(std::move(key), std::move(value)); return *this; }
		JsonValue& Push(JsonValue value) { items.push_back(std::move(value)); return *this; }

		bool IsNull() const { return type == Type::Null; }
		bool IsObject() const { return type == Type::Object; }
		bool IsArray() const { return type == Type::Array; }
		/// Member by key, or nullptr when this is not an object or the key is missing.
		const JsonValue* Find(std::string_view key) const;
		bool Has(std::string_view key) const { return Find(key) != nullptr; }
	};

	/// Parses a whole document. Rejects trailing commas, duplicate keys, missing separators and trailing content.
	GEARBOUNDCORE_API bool ParseJson(std::string_view text, JsonValue& out, std::string& error);

	/// Compact JSON in member order. Strings escape '"', '\' and control characters only, like the C# writer.
	GEARBOUNDCORE_API std::string WriteJson(const JsonValue& value);

	/// Structural equality: object member order is ignored, integers and numbers compare by type and value.
	GEARBOUNDCORE_API bool JsonEquals(const JsonValue& a, const JsonValue& b);

	/// Typed field access that records the first failure instead of throwing, so loaders read a whole
	/// object and then check Ok() once. Failed reads return 0, false or an empty value.
	class GEARBOUNDCORE_API JsonReader
	{
	public:
		int Int(const JsonValue& obj, std::string_view key);
		int64_t Long(const JsonValue& obj, std::string_view key);
		std::string Str(const JsonValue& obj, std::string_view key);
		bool Bool(const JsonValue& obj, std::string_view key, bool fallback = false);
		const JsonValue& Obj(const JsonValue& value, std::string_view where);
		const JsonValue& Obj(const JsonValue& obj, std::string_view key, std::string_view where);
		const std::vector<JsonValue>& Arr(const JsonValue& obj, std::string_view key);

		void Fail(std::string message);
		bool Ok() const { return error.empty(); }
		const std::string& Error() const { return error; }

	private:
		std::string error;
	};
}
