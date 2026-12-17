#ifndef JSON_VALUE_H
#define JSON_VALUE_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A JSON tree, for the small files mods carry: models.json and the JSON chunk
// of a .glb model (planning/future-features/KTX2-GLTF.md). The text is
// untrusted, so the reader limits nesting and turns down anything that is not
// JSON (RFC 8259) rather than guess. No GL, SDL or engine heap.
namespace json {

class Value {
public:
	enum class Type : uint8_t { null, boolean, number, string, array, object };

	Type type() const { return type_; }
	bool isNull() const { return type_ == Type::null; }
	bool isBool() const { return type_ == Type::boolean; }
	bool isNumber() const { return type_ == Type::number; }
	bool isString() const { return type_ == Type::string; }
	bool isArray() const { return type_ == Type::array; }
	bool isObject() const { return type_ == Type::object; }

	bool boolean() const { return bool_; }
	double number() const { return number_; }
	const std::string& string() const { return string_; }

	// An array's items; an object's values, in the order of its keys.
	const std::vector<Value>& items() const { return items_; }
	// An object's keys.
	const std::vector<std::string>& keys() const { return keys_; }
	size_t size() const { return items_.size(); }

	// An object's value for key (the last one if it comes twice), or a null
	// value when there is none or this is not an object.
	const Value& operator[](std::string_view key) const;
	// An array's item, or a null value past its end or when not an array.
	const Value& operator[](size_t index) const;
	bool has(std::string_view key) const;

	// The number when it is a whole number from 0 to max, else std::nullopt:
	// for the indices and counts a glTF file holds.
	std::optional<uint32_t> index(uint32_t max = UINT32_MAX) const;

private:
	friend class Reader;
	Type type_ = Type::null;
	bool bool_ = false;
	double number_ = 0.0;
	std::string string_;
	std::vector<std::string> keys_;
	std::vector<Value> items_;
};

// The tree of text, which is one JSON value with only white space around it
// (a UTF-8 byte order mark first is skipped). std::nullopt with a reason in
// error (and the byte it was found at) for anything else, for nesting deeper
// than 64, and for more than maxValues values in all.
std::optional<Value> parse(std::string_view text, std::string& error, size_t maxValues = 1u << 20);

}

#endif
