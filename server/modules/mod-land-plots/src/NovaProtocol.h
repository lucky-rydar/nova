/*
 * Wire format between the Nova addon and this module: escaping, records, chunking and
 * reassembly. Free of any AzerothCore dependency, see tests/test_protocol.cxx. The Lua
 * side is client/addons/Nova/Protocol.lua.
 */
#ifndef MOD_LAND_PLOTS_NOVA_PROTOCOL_H
#define MOD_LAND_PLOTS_NOVA_PROTOCOL_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Nova
{
    constexpr char VERSION = '1';
    constexpr std::size_t MAX_CHUNK = 220;           // bytes
    constexpr std::uint32_t MAX_REQUEST_PARTS = 64;  // client to server
    constexpr std::uint32_t MAX_REPLY_PARTS = 1000;  // server to client
    constexpr std::uint32_t MSG_ID_COUNT = 10000;
    constexpr std::uint64_t TIMEOUT_MS = 30000;
    constexpr std::size_t MAX_PENDING = 8;           // incomplete messages of one sender

    using Record = std::vector<std::string>;
    using Message = std::vector<Record>;

    // The result is printable ASCII without the two separators.
    inline std::string Escape(std::string_view field)
    {
        static constexpr char HEX[] = "0123456789ABCDEF";
        std::string out;
        out.reserve(field.size());
        for (char const c : field)
        {
            unsigned char const byte = static_cast<unsigned char>(c);
            if (byte < 32 || byte >= 127 || c == '%' || c == '~' || c == '^' || c == '|')
            {
                out += '%';
                out += HEX[byte >> 4];
                out += HEX[byte & 15];
            }
            else
                out += c;
        }

        return out;
    }

    // Empty if a '%' is not followed by two uppercase hex digits.
    inline std::optional<std::string> Unescape(std::string_view field)
    {
        auto const digit = [](char c)
        {
            return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        };
        std::string out;
        out.reserve(field.size());
        for (std::size_t i = 0; i < field.size(); ++i)
        {
            if (field[i] != '%')
            {
                out += field[i];
                continue;
            }

            if (i + 2 >= field.size() || digit(field[i + 1]) < 0 || digit(field[i + 2]) < 0)
                return std::nullopt;

            out += static_cast<char>(digit(field[i + 1]) * 16 + digit(field[i + 2]));
            i += 2;
        }

        return out;
    }

    // Records joined by '^', their fields by '~'.
    inline std::string Serialize(Message const& message)
    {
        std::string out;
        for (std::size_t r = 0; r < message.size(); ++r)
        {
            if (r)
                out += '^';

            for (std::size_t f = 0; f < message[r].size(); ++f)
            {
                if (f)
                    out += '~';

                out += Escape(message[r][f]);
            }
        }

        return out;
    }

    inline std::vector<std::string_view> Split(std::string_view text, char separator)
    {
        std::vector<std::string_view> parts;
        for (;;)
        {
            std::size_t const at = text.find(separator);
            parts.push_back(text.substr(0, at));
            if (at == std::string_view::npos)
                return parts;

            text.remove_prefix(at + 1);
        }
    }

    inline std::optional<Message> Parse(std::string_view payload)
    {
        Message message;
        for (std::string_view const record : Split(payload, '^'))
        {
            Record& fields = message.emplace_back();
            for (std::string_view const field : Split(record, '~'))
            {
                std::optional<std::string> value = Unescape(field);
                if (!value)
                    return std::nullopt;

                fields.push_back(std::move(*value));
            }
        }

        return message;
    }

    // The frames "1;<msgId>;<part>;<total>;<chunk>" of a payload, none if it needs more than maxParts.
    inline std::vector<std::string> Chunk(std::string_view payload, std::uint32_t msgId, std::uint32_t maxParts)
    {
        std::size_t const total = payload.empty() ? 1 : (payload.size() + MAX_CHUNK - 1) / MAX_CHUNK;
        if (total > maxParts)
            return {};

        std::vector<std::string> frames;
        for (std::size_t part = 0; part < total; ++part)
        {
            std::string frame{ VERSION };
            frame += ';' + std::to_string(msgId % MSG_ID_COUNT) + ';' + std::to_string(part + 1) + ';'
                + std::to_string(total) + ';';
            frame += payload.substr(part * MAX_CHUNK, MAX_CHUNK);
            frames.push_back(std::move(frame));
        }

        return frames;
    }

    // Puts the frames of one sender back together. Other versions and malformed frames are ignored.
    class Reassembler
    {
    public:
        explicit Reassembler(std::uint32_t maxParts = MAX_REQUEST_PARTS) : _maxParts(maxParts) { }

        // The payload once its last missing frame arrives.
        std::optional<std::string> Add(std::string_view frame, std::uint64_t nowMs)
        {
            for (auto itr = _pending.begin(); itr != _pending.end();)
            {
                if (nowMs - itr->second.started >= TIMEOUT_MS)
                    itr = _pending.erase(itr);
                else
                    ++itr;
            }

            if (frame.size() < 2 || frame[0] != VERSION || frame[1] != ';')
                return std::nullopt;

            frame.remove_prefix(2);
            std::uint32_t msgId = 0, part = 0, total = 0;
            if (!TakeNumber(frame, msgId) || !TakeNumber(frame, part) || !TakeNumber(frame, total))
                return std::nullopt;

            if (msgId >= MSG_ID_COUNT || !part || part > total || total > _maxParts || frame.size() > MAX_CHUNK
                || !std::all_of(frame.begin(), frame.end(), [](char c) { return c >= 32 && c < 127; }))
                return std::nullopt;

            auto itr = _pending.find(msgId);
            // The id was reused before the old message completed.
            if (itr != _pending.end() && (itr->second.parts.size() != total
                || (itr->second.parts[part - 1] && *itr->second.parts[part - 1] != frame)))
            {
                _pending.erase(itr);
                itr = _pending.end();
            }

            if (itr == _pending.end())
            {
                if (_pending.size() >= MAX_PENDING)
                    _pending.erase(std::min_element(_pending.begin(), _pending.end(),
                        [](auto const& a, auto const& b) { return a.second.started < b.second.started; }));

                itr = _pending.emplace(msgId, Pending{ nowMs, 0, {} }).first;
                itr->second.parts.resize(total);
            }

            Pending& pending = itr->second;
            if (pending.parts[part - 1])
                return std::nullopt;

            pending.parts[part - 1] = std::string(frame);
            if (++pending.received < total)
                return std::nullopt;

            std::string payload;
            for (std::optional<std::string> const& chunk : pending.parts)
                payload += *chunk;

            _pending.erase(itr);
            return payload;
        }

    private:
        struct Pending
        {
            std::uint64_t started;
            std::uint32_t received;
            std::vector<std::optional<std::string>> parts;
        };

        // Reads up to 4 digits and the ';' after them.
        static bool TakeNumber(std::string_view& text, std::uint32_t& value)
        {
            std::size_t length = 0;
            value = 0;
            while (length < text.size() && length < 4 && text[length] >= '0' && text[length] <= '9')
                value = value * 10 + (text[length++] - '0');

            if (!length || length >= text.size() || text[length] != ';')
                return false;

            text.remove_prefix(length + 1);
            return true;
        }

        std::uint32_t _maxParts;
        std::map<std::uint32_t, Pending> _pending;
    };
}

#endif
