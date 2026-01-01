#include "sheet.hpp"

#include "judge.hpp"
#include "parse.hpp"

#include <optional>
#include <vector>

namespace redline {

namespace {

enum class Kind { Expression, Equation };

struct Row {
    std::optional<Line> line;
    Kind kind = Kind::Expression;
    std::string status = "start";
    std::string note;
    int hit = -1;
    std::string raw;
};

std::string_view statusOf(Verdict verdict) {
    switch (verdict) {
    case Verdict::Same:
        return "same";
    case Verdict::Differ:
        return "red";
    case Verdict::Unsure:
        return "unsure";
    case Verdict::Gains:
        return "gains";
    }
    return "start";
}

std::string_view trimmed(std::string_view text) {
    std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::vector<std::string_view> splitLines(std::string_view text) {
    std::vector<std::string_view> lines;
    std::size_t start = 0;
    while (true) {
        std::size_t end = text.find('\n', start);
        lines.push_back(text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
        if (end == std::string_view::npos) {
            return lines;
        }
        start = end + 1;
    }
}

void escapeHtml(std::string& out, std::string_view text) {
    for (char c : text) {
        switch (c) {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        default:
            out += c;
        }
    }
}

void escapeJson(std::string& out, std::string_view text) {
    for (char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            out += ' ';
        } else {
            out += c;
        }
    }
}

std::string rowHtml(const Row& row) {
    std::string out;
    if (!row.line) {
        escapeHtml(out, row.raw);
        return out;
    }
    const Line& line = *row.line;
    if (line.leading) {
        out += "= ";
    }
    for (std::size_t i = 0; i < line.parts.size(); ++i) {
        if (i > 0) {
            out += " = ";
        }
        bool hit = static_cast<int>(i) == row.hit;
        if (hit) {
            out += "<span class=\"hit\">";
        }
        line.parts[i]->html(out);
        if (hit) {
            out += "</span>";
        }
    }
    return out;
}

const Node& lastPart(const Row& row) { return *row.line->parts.back(); }

void judgeChain(Row& row, std::size_t from) {
    const auto& parts = row.line->parts;
    for (std::size_t i = from; i + 1 < parts.size(); ++i) {
        Finding finding = compareExpressions(*parts[i], *parts[i + 1]);
        if (finding.verdict != Verdict::Same) {
            row.status = statusOf(finding.verdict);
            row.note = finding.note;
            row.hit = static_cast<int>(i + 1);
            return;
        }
    }
}

void judgeRow(Row& row, const Row* above) {
    const auto& parts = row.line->parts;
    std::size_t chainFrom = 0;
    if (!row.line->leading && parts.size() >= 2 && compareExpressions(*parts[0], *parts[1]).verdict != Verdict::Same) {
        row.kind = Kind::Equation;
        chainFrom = 1;
    }
    std::optional<Finding> link;
    if (above && row.line->leading) {
        link = compareExpressions(lastPart(*above), *parts[0]);
    } else if (above && row.kind == Kind::Expression && above->kind == Kind::Expression) {
        link = compareExpressions(lastPart(*above), *parts[0]);
    } else if (above && row.kind == Kind::Equation && above->kind == Kind::Equation) {
        const auto& previous = above->line->parts;
        link = compareEquations(*previous[0], *previous[1], *parts[0], *parts[1]);
    }
    if (link && link->verdict != Verdict::Same) {
        row.status = statusOf(link->verdict);
        row.note = link->note;
        return;
    }
    if (link) {
        row.status = "same";
    }
    judgeChain(row, chainFrom);
}

}

std::string checkSheet(std::string_view text) {
    std::vector<Row> rows;
    for (std::string_view raw : splitLines(text)) {
        Row& row = rows.emplace_back();
        row.raw = std::string{trimmed(raw)};
    }
    const Row* above = nullptr;
    bool broken = false;
    for (Row& row : rows) {
        if (row.raw.empty()) {
            row.status = "gap";
            above = nullptr;
            broken = false;
            continue;
        }
        try {
            row.line = parseLine(row.raw);
        } catch (const ParseError& error) {
            row.status = "bad";
            row.note = error.what();
            continue;
        }
        judgeRow(row, above);
        if (broken) {
            row.status = "after";
            row.note.clear();
            row.hit = -1;
        }
        broken = broken || row.status == "red";
        above = &row;
    }
    std::string out = "[";
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Row& row = rows[i];
        out += i == 0 ? "{" : ",{";
        out += "\"s\":\"" + row.status + "\",\"h\":\"";
        escapeJson(out, rowHtml(row));
        out += "\",\"n\":\"";
        escapeJson(out, row.note);
        out += "\"}";
    }
    out += "]";
    return out;
}

}