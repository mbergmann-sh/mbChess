// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - tournament output (events.h): the report as HTML (standings with tie-breaks,
// crosstable or progress table, the pairings of all rounds), the pairing list of one
// round to hang up, PDF from either, the standings as CSV, the FIDE Tournament Report
// File (TRF-16) and the import of a participant list (CSV) for guests.
#pragma once

#include "events.h"

#include <QString>
#include <QVector>

namespace events {

enum ReportPart {
    ReportStandings = 0x1,
    ReportCrosstable = 0x2, // round robin: crosstable, Swiss: progress table
    ReportPairings = 0x4,   // all rounds
    ReportParticipants = 0x8,
    ReportAll = 0xf
};

QString htmlReport(const Event &e, int parts = ReportAll);
QString roundHtml(const Event &e, int round); // pairing list of one round (with results)
bool writePdf(const QString &html, const QString &file, bool landscape = false);
bool writeText(const QString &text, const QString &file, bool bom = false);

QString standingsCsv(const Event &e);
QString trf(const Event &e);

// A participant list as CSV: separator ; , or tab; an optional header row names the
// columns (name/first name/last name, club/verein, elo, dwz, title/titel, fide id,
// country/land/fed, born/geburtsjahr); without a header: name, club, Elo, DWZ, title.
QVector<Participant> parseParticipantsCsv(const QString &text);

} // namespace events
