#include "json_value.h"

#include <cmath>

namespace json {

namespace {

const Value& nullValue()
{
	static const Value none;
	return none;
}

constexpr int kMaxDepth = 64;

}

const Value& Value::operator[](std::string_view key) const
{
	if (type_ != Type::object)
		return nullValue();
	for (size_t i = keys_.size(); i-- > 0;)
		if (keys_[i] == key)
			return items_[i];
	return nullValue();
}

const Value& Value::operator[](size_t index) const
{
	if (type_ != Type::array || index >= items_.size())
		return nullValue();
	return items_[index];
}

bool Value::has(std::string_view key) const
{
	if (type_ != Type::object)
		return false;
	for (const std::string& k : keys_)
		if (k == key)
			return true;
	return false;
}

std::optional<uint32_t> Value::index(uint32_t max) const
{
	if (type_ != Type::number || !(number_ >= 0.0) || number_ > double(max) || number_ != std::floor(number_))
		return std::nullopt;
	return uint32_t(number_);
}

class Reader {
public:
	Reader(std::string_view text, size_t maxValues) : s_(text), budget_(maxValues)
	{
		if (s_.substr(0, 3) == "\xEF\xBB\xBF")
			p_ = 3;
	}

	std::optional<Value> document(std::string& error)
	{
		Value root;
		if (!value(root, 0))
			return fail(error);
		space();
		if (p_ != s_.size()) {
			bad("text after the value");
			return fail(error);
		}
		return root;
	}

private:
	std::optional<Value> fail(std::string& error) const
	{
		error = std::string(why_.empty() ? "not JSON" : why_) + " at byte " + std::to_string(p_);
		return std::nullopt;
	}

	// why is a literal: kept, not copied
	bool bad(std::string_view why)
	{
		if (why_.empty())
			why_ = why;
		return false;
	}

	std::nullopt_t none(std::string_view why)
	{
		bad(why);
		return std::nullopt;
	}

	void space()
	{
		while (p_ < s_.size() && (s_[p_] == ' ' || s_[p_] == '\t' || s_[p_] == '\r' || s_[p_] == '\n'))
			++p_;
	}

	bool take(char c)
	{
		space();
		if (p_ < s_.size() && s_[p_] == c) {
			++p_;
			return true;
		}
		return false;
	}

	bool word(std::string_view w)
	{
		if (s_.substr(p_, w.size()) != w)
			return bad("not JSON");
		p_ += w.size();
		return true;
	}

	bool value(Value& out, int depth)
	{
		if (depth >= kMaxDepth)
			return bad("nested too deep");
		if (budget_ == 0)
			return bad("too many values");
		--budget_;
		space();
		if (p_ >= s_.size())
			return bad("ends early");
		switch (s_[p_]) {
		case '{': return object(out, depth);
		case '[': return array(out, depth);
		case '"': {
			std::optional<std::string> text = string();
			if (!text)
				return false;
			out.type_ = Value::Type::string;
			out.string_ = std::move(*text);
			return true;
		}
		case 't':
			out.type_ = Value::Type::boolean;
			out.bool_ = true;
			return word("true");
		case 'f':
			out.type_ = Value::Type::boolean;
			return word("false");
		case 'n':
			return word("null");
		default: {
			const std::optional<double> n = number();
			if (!n)
				return false;
			out.type_ = Value::Type::number;
			out.number_ = *n;
			return true;
		}
		}
	}

	bool object(Value& out, int depth)
	{
		out.type_ = Value::Type::object;
		++p_;
		if (take('}'))
			return true;
		for (;;) {
			space();
			std::optional<std::string> key = string();
			if (!key)
				return bad("a key must be a string");
			if (!take(':'))
				return bad("':' missing");
			out.keys_.push_back(std::move(*key));
			out.items_.emplace_back();
			if (!value(out.items_.back(), depth + 1))
				return false;
			if (take('}'))
				return true;
			if (!take(','))
				return bad("',' or '}' missing");
		}
	}

	bool array(Value& out, int depth)
	{
		out.type_ = Value::Type::array;
		++p_;
		if (take(']'))
			return true;
		for (;;) {
			out.items_.emplace_back();
			if (!value(out.items_.back(), depth + 1))
				return false;
			if (take(']'))
				return true;
			if (!take(','))
				return bad("',' or ']' missing");
		}
	}

	static void appendUtf8(std::string& out, uint32_t cp)
	{
		if (cp < 0x80) {
			out += char(cp);
		} else if (cp < 0x800) {
			out += char(0xC0 | (cp >> 6));
			out += char(0x80 | (cp & 0x3F));
		} else if (cp < 0x10000) {
			out += char(0xE0 | (cp >> 12));
			out += char(0x80 | ((cp >> 6) & 0x3F));
			out += char(0x80 | (cp & 0x3F));
		} else {
			out += char(0xF0 | (cp >> 18));
			out += char(0x80 | ((cp >> 12) & 0x3F));
			out += char(0x80 | ((cp >> 6) & 0x3F));
			out += char(0x80 | (cp & 0x3F));
		}
	}

	bool hex4(uint32_t& cp)
	{
		if (s_.size() - p_ < 4)
			return bad("ends early");
		cp = 0;
		for (int i = 0; i < 4; ++i) {
			const char h = s_[p_++];
			cp <<= 4;
			if (h >= '0' && h <= '9') cp |= uint32_t(h - '0');
			else if (h >= 'a' && h <= 'f') cp |= uint32_t(h - 'a' + 10);
			else if (h >= 'A' && h <= 'F') cp |= uint32_t(h - 'A' + 10);
			else return bad("bad \\u escape");
		}
		return true;
	}

	std::optional<std::string> string()
	{
		std::string out;
		if (p_ >= s_.size() || s_[p_] != '"')
			return none("not JSON");
		++p_;
		while (p_ < s_.size()) {
			const char c = s_[p_++];
			switch (c) {
			case '"':
				return out;
			case '\\':
				if (!escape(out))
					return std::nullopt;
				break;
			default:
				if (static_cast<unsigned char>(c) < 0x20)
					return none("control character in a string");
				out += c;
			}
		}
		return none("string not closed");
	}

	// after a backslash
	bool escape(std::string& text)
	{
		if (p_ >= s_.size())
			return bad("string not closed");
		switch (s_[p_++]) {
		case '"': text += '"'; break;
		case '\\': text += '\\'; break;
		case '/': text += '/'; break;
		case 'b': text += '\b'; break;
		case 'f': text += '\f'; break;
		case 'n': text += '\n'; break;
		case 'r': text += '\r'; break;
		case 't': text += '\t'; break;
		case 'u': {
			uint32_t cp = 0;
			if (!hex4(cp))
				return false;
			if (cp >= 0xD800 && cp < 0xDC00 && s_.substr(p_, 2) == "\\u") {
				p_ += 2;
				uint32_t low = 0;
				if (!hex4(low))
					return false;
				if (low < 0xDC00 || low >= 0xE000)
					return bad("bad surrogate pair");
				cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
			}
			appendUtf8(text, cp);
			break;
		}
		default:
			return bad("bad escape");
		}
		return true;
	}

	static bool digit(char c) { return c >= '0' && c <= '9'; }

	// RFC 8259's grammar, converted without the C library so that the
	// locale cannot change it: up to 19 significant digits, then scaled by an
	// exact power of ten where one exists
	std::optional<double> number()
	{
		bool negative = false;
		if (p_ < s_.size() && s_[p_] == '-') {
			negative = true;
			++p_;
		}
		if (p_ >= s_.size() || !digit(s_[p_]))
			return none("not JSON");
		uint64_t mantissa = 0;
		int digits = 0;
		int exponent = 0;
		auto addDigit = [&](char c, bool fraction) {
			if (digits < 19) {
				mantissa = mantissa * 10 + uint64_t(c - '0');
				if (mantissa)
					++digits;
				if (fraction)
					--exponent;
			} else if (!fraction) {
				++exponent;
			}
		};
		if (s_[p_] == '0') {
			++p_;
		} else {
			while (p_ < s_.size() && digit(s_[p_]))
				addDigit(s_[p_++], false);
		}
		if (p_ < s_.size() && s_[p_] == '.') {
			++p_;
			if (p_ >= s_.size() || !digit(s_[p_]))
				return none("digit missing after '.'");
			while (p_ < s_.size() && digit(s_[p_]))
				addDigit(s_[p_++], true);
		}
		if (p_ < s_.size() && (s_[p_] == 'e' || s_[p_] == 'E')) {
			++p_;
			bool negativeExp = false;
			if (p_ < s_.size() && (s_[p_] == '+' || s_[p_] == '-'))
				negativeExp = s_[p_++] == '-';
			if (p_ >= s_.size() || !digit(s_[p_]))
				return none("digit missing in exponent");
			int e = 0;
			while (p_ < s_.size() && digit(s_[p_])) {
				if (e < 100000)
					e = e * 10 + (s_[p_] - '0');
				++p_;
			}
			exponent += negativeExp ? -e : e;
		}
		double v = double(mantissa);
		if (mantissa == 0)
			v = 0.0;
		else if (exponent > 0)
			v *= std::pow(10.0, exponent > 400 ? 400 : exponent);
		else if (exponent < 0) {
			// two steps keep 1e-320 and the like from rounding to zero early
			int e = -exponent;
			if (e > 300) {
				v /= 1e300;
				e -= 300;
			}
			v /= std::pow(10.0, e > 400 ? 400 : e);
		}
		if (!std::isfinite(v))
			return none("number out of range");
		return negative ? -v : v;
	}

	std::string_view s_;
	size_t p_ = 0;
	size_t budget_;
	std::string_view why_;
};

std::optional<Value> parse(std::string_view text, std::string& error, size_t maxValues)
{
	return Reader(text, maxValues).document(error);
}

}
