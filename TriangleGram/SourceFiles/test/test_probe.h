#pragma once

#include "base/basic_types.h"
#include "test/test_log.h"

#include <QtCore/QString>

#include <vector>

namespace Test {

enum class RoundTripState {
	Paired,
	NoIssue,
	AmbiguousIssue,
	NoAnswer,
	NotLater,
	AmbiguousAnswer,
	OutstandingBeforeMark,
};

[[nodiscard]] QString RoundTripStateName(RoundTripState state);

struct TimedRow {
	QString row;
	crl::time at = 0;
};

struct RoundTrip {
	RoundTripState state = RoundTripState::NoIssue;
	crl::time issueAtMs = 0;
	crl::time answerAtMs = 0;
	crl::time roundTripMs = 0;
	int issues = 0;
	int answers = 0;
	int dropped = 0;
	int preIssues = 0;
	int preAnswers = 0;
	QString observation;

	[[nodiscard]] bool paired() const {
		return state == RoundTripState::Paired;
	}
};

[[nodiscard]] QString ProbeWindowText(
	const QString &name,
	int from,
	int till,
	const std::vector<QString> &rows,
	NumberFormat format);

[[nodiscard]] QString ProbeCountText(
	int expected,
	int actual,
	const QString &window,
	NumberFormat format);

[[nodiscard]] QString RoundTripText(
	const QString &key,
	const RoundTrip &trip,
	const std::vector<QString> &discarded,
	const QString &window,
	NumberFormat format);

class Probe final {
public:
	explicit Probe(QString name);

	void record(const QString &row);

	void recordIssue(const QString &key, const QString &row);
	void recordAnswer(const QString &key, const QString &row);

	[[nodiscard]] int mark() const;

	[[nodiscard]] std::vector<QString> rowsSince(int mark) const;
	[[nodiscard]] int countSince(int mark) const;
	[[nodiscard]] int countSince(int mark, const QString &part) const;
	[[nodiscard]] bool sawSince(int mark, const QString &part) const;

	[[nodiscard]] std::vector<TimedRow> timedRowsSince(int mark) const;
	[[nodiscard]] std::vector<TimedRow> timedRowsSince(
		int mark,
		const QString &part) const;

	void checkSawSince(int mark, const QString &part, const QString &what);
	void checkNoneSince(int mark, const QString &part, const QString &what);
	void checkCountSince(
		int mark,
		const QString &part,
		int expected,
		const QString &what);

	[[nodiscard]] RoundTrip roundTripSince(int mark, const QString &key) const;

	RoundTrip checkRoundTripSince(
		int mark,
		const QString &key,
		const QString &what);

	[[nodiscard]] const QString &name() const;

private:
	enum class Role {
		Plain,
		Issue,
		Answer,
	};

	struct Record {
		QString text;
		QString key;
		crl::time at = 0;
		Role role = Role::Plain;
	};

	void push(Role role, const QString &key, const QString &text);

	[[nodiscard]] QString windowDetails(int mark, NumberFormat format) const;

	QString _name;
	std::vector<Record> _rows;

};

class DiscriminatingScan final {
public:
	DiscriminatingScan(QString name, QString subjectWhat, QString controlWhat);

	void examined(int count = 1);
	void matchedSubject(const QString &detail = QString());
	void matchedControl(const QString &detail = QString());

	bool report();

	[[nodiscard]] QString tallyText(NumberFormat format) const;
	[[nodiscard]] QString refusalText(NumberFormat format) const;

	[[nodiscard]] int examinedCount() const;
	[[nodiscard]] int subjectCount() const;
	[[nodiscard]] int controlCount() const;

private:
	QString _name;
	QString _subjectWhat;
	QString _controlWhat;
	std::vector<QString> _subjectDetails;
	std::vector<QString> _controlDetails;
	int _examined = 0;
	int _subjects = 0;
	int _controls = 0;

};

}
