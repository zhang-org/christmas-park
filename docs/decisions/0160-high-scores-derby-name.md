# 0160: Winter Derby's High Scores row always shows who got it

Date: 2026-12-14 · Status: accepted (Adam)

## Decision
On the High Scores list, Winter Derby's row shows only its Cross-country score and who got it, for example
`Winter Derby   99999  Cherry`. Before, it read `Cross-country 99999  Cherry`, which is too wide with a 5-digit score,
so the list left the name off.

Cross-country is Winter Derby's only score, so the word added nothing. The widest row is now 161 of 216 px.
The Top 5 page still has the "Cross-country" heading. The other games' rows are unchanged.

## Not changed
Snowball Fight's row ("Endless 9999  Cherry") is still 1 px too wide with a 4-digit Endless record. In that case
the name is still left off, and the Top 5 shows it.
