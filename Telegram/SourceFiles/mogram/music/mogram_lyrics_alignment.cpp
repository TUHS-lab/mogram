// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
#include "mogram/music/mogram_lyrics_alignment.h"

#include "mogram/asr/mogram_asr.h"

#include <QtCore/QHash>
#include <QtCore/QRegularExpression>

#include <algorithm>
#include <cstdlib>
#include <memory>

namespace Mogram::Music {
namespace {

constexpr auto kMaxTokens = 4096;
constexpr auto kMaxGapLines = 4;
constexpr auto kMaxGapMs = 12000;

struct Token {
	int id;
	int from;
	int to;
	int weight;
};

struct HeardToken {
	int id;
	int word;
};

struct Row {
	int line;
	int begin;
	int end;
	qint64 startMs = kUntimedLyricMs;
	qint64 endMs = 0;
};

[[nodiscard]] const QRegularExpression &WordPattern() {
	static const auto result = QRegularExpression(
		uR"([\p{L}\p{N}][\p{L}\p{N}\p{M}]*)"_q);
	return result;
}

[[nodiscard]] QString Normalize(QString text) {
	return text.normalized(QString::NormalizationForm_KC)
		.toCaseFolded()
		.replace(u'ё', u'е');
}

// Weighted longest common subsequence. Among equally good paths, prefer
// similar relative positions so a repeated chorus doesn't all match one verse.
[[nodiscard]] std::vector<int> FindMatches(
		std::span<const Token> source,
		std::span<const HeardToken> heard) {
	enum class Step : uint8 { Up, Left, Match };
	const auto n = int(source.size());
	const auto m = int(heard.size());
	constexpr auto kWeightUnit = int64(kMaxTokens) * kMaxTokens * kMaxTokens + 1;
	auto path = std::make_unique_for_overwrite<Step[]>(size_t(n) * m);
	auto scores = std::vector<int64>(m + 1);
	for (auto i = 0; i != n; ++i) {
		auto diagonal = int64(0);
		auto steps = path.get() + size_t(i) * m;
		for (auto j = 0; j != m; ++j) {
			const auto above = scores[j + 1];
			const auto left = scores[j];
			auto best = std::max(above, left);
			auto step = (above >= left) ? Step::Up : Step::Left;
			if (source[i].id == heard[j].id) {
				const auto distance = std::abs(i * m - j * n);
				const auto matched = diagonal + source[i].weight * kWeightUnit - distance;
				if (matched >= best) {
					best = matched;
					step = Step::Match;
				}
			}
			scores[j + 1] = best;
			steps[j] = step;
			diagonal = above;
		}
	}
	auto matches = std::vector<int>(n, -1);
	for (auto i = n, j = m; i && j;) {
		switch (path[size_t(i - 1) * m + j - 1]) {
		case Step::Up: --i; break;
		case Step::Left: --j; break;
		case Step::Match: matches[--i] = heard[--j].word; break;
		}
	}
	return matches;
}

// Расстояние Левенштейна, для коротких слов (до 64 символов).
[[nodiscard]] int EditDistance(QStringView a, QStringView b) {
	const auto n = int(a.size());
	const auto m = int(b.size());
	auto row = std::vector<int>(m + 1);
	for (auto j = 0; j <= m; ++j) {
		row[j] = j;
	}
	for (auto i = 1; i <= n; ++i) {
		auto diagonal = row[0];
		row[0] = i;
		for (auto j = 1; j <= m; ++j) {
			const auto above = row[j];
			row[j] = std::min({
				row[j] + 1,
				row[j - 1] + 1,
				diagonal + ((a[i - 1] == b[j - 1]) ? 0 : 1),
			});
			diagonal = above;
		}
	}
	return row[m];
}

// Распознанное слово, которого нет в тексте дословно, считается словом
// текста, если отличается от него на одну-две буквы («щас» и «сейчас» нет,
// «ничо» и «ничё», «gonna» и «gona» да). При двух равных кандидатах слово
// остаётся неопознанным.
[[nodiscard]] int FuzzyId(
		const QString &heard,
		const std::vector<std::pair<QString, int>> &vocabulary) {
	const auto length = int(heard.size());
	if (length < 3 || length > 64) {
		return 0;
	}
	auto best = 0;
	auto bestDistance = 1000;
	auto ambiguous = false;
	for (const auto &[word, id] : vocabulary) {
		const auto other = int(word.size());
		if (other < 3 || std::abs(other - length) > 2) {
			continue;
		}
		const auto limit = std::max(length, other) >= 7 ? 2 : 1;
		const auto distance = EditDistance(heard, word);
		if (distance > limit) {
			continue;
		} else if (distance < bestDistance) {
			best = id;
			bestDistance = distance;
			ambiguous = false;
		} else if (distance == bestDistance && id != best) {
			ambiguous = true;
		}
	}
	return ambiguous ? 0 : best;
}

void FillLineGaps(std::vector<Row> &rows) {
	auto left = -1;
	for (auto right = 0; right < int(rows.size()); ++right) {
		if (rows[right].startMs == kUntimedLyricMs) {
			continue;
		}
		if (left >= 0) {
			const auto missing = right - left - 1;
			const auto from = rows[left].endMs;
			const auto gap = rows[right].startMs - from;
			if (missing <= kMaxGapLines && gap >= 450 * missing && gap <= kMaxGapMs) {
				// Пропущенные строки делят промежуток по длине, а не поровну.
				auto total = 0;
				for (auto i = 1; i <= missing; ++i) {
					total += rows[left + i].end - rows[left + i].begin;
				}
				auto passed = 0;
				for (auto i = 1; i <= missing; ++i) {
					rows[left + i].startMs = total
						? (from + gap * passed / (total + 1) + gap / (2 * (total + 1)))
						: (from + gap * i / (missing + 1));
					passed += rows[left + i].end - rows[left + i].begin;
				}
			}
		}
		left = right;
	}
}

} // namespace

std::vector<Asr::TimedWord> CompensateAsrDelay(
		std::span<const Asr::TimedWord> words) {
	// Задержка выдачи слова у TDT/RNNT плюс запас, чтобы строка
	// появлялась чуть раньше голоса, а не после него.
	constexpr auto kLeadMs = 220;
	auto result = std::vector<Asr::TimedWord>(words.begin(), words.end());
	for (auto &word : result) {
		word.startMs = std::max(word.startMs - kLeadMs, qint64(0));
		word.endMs = std::max(word.endMs - kLeadMs, word.startMs);
	}
	return result;
}

Lyrics AlignLyrics(Lyrics source, std::span<const Asr::TimedWord> heard) {
	if (!source.found || source.synced || heard.empty() || heard.size() > kMaxTokens) {
		return source;
	}
	const auto compensated = CompensateAsrDelay(heard);
	heard = compensated;
	auto vocabulary = QHash<QString, int>();
	auto tokens = std::vector<Token>();
	auto rows = std::vector<Row>();
	for (auto i = 0; i < int(source.lines.size()); ++i) {
		const auto &text = source.lines[i].text;
		const auto label = QStringView(text).trimmed();
		if (label.startsWith(u'[') && label.endsWith(u']')) {
			continue;
		}
		const auto begin = int(tokens.size());
		auto words = WordPattern().globalMatch(text);
		while (words.hasNext()) {
			if (tokens.size() == kMaxTokens) {
				return source;
			}
			const auto word = words.next();
			auto &id = vocabulary[Normalize(word.captured())];
			if (!id) {
				id = int(vocabulary.size());
			}
			const auto weight = word.capturedLength() >= 4 ? 3 : 1;
			tokens.push_back({ id, int(word.capturedStart()), int(word.capturedEnd()), weight });
		}
		if (begin != int(tokens.size())) {
			rows.push_back({ i, begin, int(tokens.size()) });
		}
	}
	if (rows.empty()) {
		return source;
	}
	auto vocabularyList = std::vector<std::pair<QString, int>>();
	vocabularyList.reserve(vocabulary.size());
	for (auto i = vocabulary.begin(); i != vocabulary.end(); ++i) {
		vocabularyList.emplace_back(i.key(), i.value());
	}
	auto fuzzy = QHash<QString, int>();
	auto heardTokens = std::vector<HeardToken>();
	heardTokens.reserve(heard.size());
	for (auto i = 0; i < int(heard.size()); ++i) {
		auto words = WordPattern().globalMatch(heard[i].text);
		while (words.hasNext()) {
			if (heardTokens.size() == kMaxTokens) {
				return source;
			}
			const auto word = Normalize(words.next().captured());
			auto id = vocabulary.value(word);
			if (!id) {
				const auto cached = fuzzy.constFind(word);
				id = (cached != fuzzy.cend())
					? *cached
					: *fuzzy.insert(word, FuzzyId(word, vocabularyList));
			}
			heardTokens.push_back({ id, i });
		}
	}
	if (heardTokens.empty()) {
		return source;
	}
	const auto matches = FindMatches(tokens, heardTokens);
	const auto matched = std::count_if(matches.begin(), matches.end(), [](int i) { return i >= 0; });
	if ((matched < 4 && matched != int(tokens.size()))
		|| matched * 3 < int(tokens.size()) || matched * 4 < int(heardTokens.size())) {
		return source;
	}
	auto anchorCount = 0;
	auto previousStart = kUntimedLyricMs;
	for (auto &row : rows) {
		auto first = -1;
		auto last = -1;
		auto weight = 0;
		for (auto i = row.begin; i != row.end; ++i) {
			if (matches[i] >= 0) {
				first = (first < 0) ? i : first;
				last = i;
				weight += tokens[i].weight;
			}
		}
		if (weight < 2 && (first < 0 || row.end - row.begin != 1)) {
			continue;
		}
		const auto lead = std::min(600, (first - row.begin) * 200);
		const auto firstWord = heard[matches[first]].startMs;
		const auto start = std::max(previousStart + 1, firstWord - lead);
		if (start > firstWord) {
			continue;
		}
		row.startMs = previousStart = start;
		row.endMs = heard[matches[last]].endMs;
		++anchorCount;
	}
	if (anchorCount < std::min(2, int(rows.size()))) {
		return source;
	}
	FillLineGaps(rows);
	// Keep exact word timing only on fully matched lines. Interpolated or
	// partially matched lines use the player's existing line highlight.
	auto next = int(source.lines.size());
	auto timestamp = (rows.back().startMs == kUntimedLyricMs)
		? kUntimedLyricMs
		: std::max(rows.back().startMs + 1, rows.back().endMs);
	for (auto row = rows.rbegin(); row != rows.rend(); ++row) {
		while (--next > row->line) {
			source.lines[next].timeMs = timestamp;
		}
		auto &line = source.lines[row->line];
		const auto timestampAfter = timestamp; // начало следующей строки
		line.timeMs = timestamp = row->startMs;
		if (line.timeMs == kUntimedLyricMs) {
			continue;
		}
		if (row != rows.rbegin() && std::prev(row)->startMs == kUntimedLyricMs) {
			line.untilMs = std::max(line.timeMs + 1, row->endMs);
		}
		const auto count = row->end - row->begin;
		const auto known = int(std::count_if(
			matches.begin() + row->begin,
			matches.begin() + row->end,
			[](int i) { return i >= 0; }));
		if (known == count) {
			line.words.reserve(count);
			for (auto i = row->begin; i != row->end; ++i) {
				const auto &word = heard[matches[i]];
				if (i != row->begin && matches[i] == matches[i - 1]) {
					line.words.back().to = tokens[i].to;
				} else {
					line.words.push_back({ word.startMs, word.endMs, tokens[i].from, tokens[i].to });
				}
			}
			continue;
		} else if (known * 2 < count) {
			continue;
		}
		// Строка совпала больше чем наполовину: слова без пары получают
		// время между соседними узнанными словами по своей длине.
		auto starts = std::vector<qint64>(count, -1);
		auto ends = std::vector<qint64>(count, -1);
		for (auto i = 0; i != count; ++i) {
			if (const auto m = matches[row->begin + i]; m >= 0) {
				starts[i] = heard[m].startMs;
				ends[i] = heard[m].endMs;
			}
		}
		auto matchedChars = 0;
		auto matchedMs = qint64(0);
		for (auto i = 0; i != count; ++i) {
			if (starts[i] >= 0) {
				matchedChars += tokens[row->begin + i].to - tokens[row->begin + i].from;
				matchedMs += std::max(qint64(1), ends[i] - starts[i]);
			}
		}
		const auto msPerChar = std::clamp(
			matchedChars ? (matchedMs / matchedChars) : qint64(70),
			qint64(40),
			qint64(250));
		const auto nextStart = (row == rows.rbegin()) ? kUntimedLyricMs : timestampAfter;
		auto valid = true;
		for (auto i = 0; i != count && valid;) {
			if (starts[i] >= 0) {
				++i;
				continue;
			}
			auto j = i;
			auto chars = 0;
			while (j != count && starts[j] < 0) {
				chars += tokens[row->begin + j].to - tokens[row->begin + j].from;
				++j;
			}
			const auto from = i ? ends[i - 1] : row->startMs;
			auto till = (j != count) ? starts[j] : (from + msPerChar * chars);
			if (j == count && nextStart != kUntimedLyricMs) {
				till = std::min(till, nextStart);
			}
			if (till <= from) {
				valid = false;
				break;
			}
			auto passed = 0;
			for (auto k = i; k != j; ++k) {
				const auto length = tokens[row->begin + k].to - tokens[row->begin + k].from;
				starts[k] = from + (till - from) * passed / std::max(chars, 1);
				passed += length;
				ends[k] = from + (till - from) * passed / std::max(chars, 1);
			}
			i = j;
		}
		if (!valid) {
			continue;
		}
		line.words.reserve(count);
		for (auto i = 0; i != count; ++i) {
			const auto index = row->begin + i;
			if (i && matches[index] >= 0 && matches[index] == matches[index - 1]) {
				line.words.back().to = tokens[index].to;
			} else {
				line.words.push_back({
					starts[i],
					std::max(starts[i] + 1, ends[i]),
					tokens[index].from,
					tokens[index].to,
				});
			}
		}
	}
	while (--next >= 0) {
		source.lines[next].timeMs = timestamp;
	}
	source.synced = true;
	return source;
}

} // namespace Mogram::Music
