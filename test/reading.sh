#!/bin/sh
# Verify operators, ratios, dates, addresses, network addresses, times with seconds,
# fractions, money, units, Roman numerals, initials, accented Latin letters, and traps.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/kanti-reading.XXXXXX")
trap 'rm -f "$dir/a.wav" "$dir/b.wav"; rmdir "$dir"' EXIT

same() {
    ./kanti "$1" "$dir/a.wav" >/dev/null
    ./kanti "$2" "$dir/b.wav" >/dev/null
    cmp "$dir/a.wav" "$dir/b.wav" || { echo "Mismatch: [$1] vs [$2]" >&2; exit 1; }
}

# Accented Latin (Issue #8)
same "I like Dvořák." "I like Dvorak."
same "The Škoda is here." "The Skoda is here."
same "We flew to Łódź." "We flew to Lodz."
same "President Erdoğan spoke." "President Erdogan spoke."
same "Call Mr. Nguyễn." "Call Mr. Nguyen."
same "Lech Wałęsa spoke." "Lech Walesa spoke."

# Operators, ratios, fractions, no. N
same "Enter a value ≥ 18." "Enter a value greater than or equal to 18."
same "Keep it ≤ 5 kg." "Keep it less than or equal to 5 kg."
same "Divide 48 ÷ 6 to get 8." "Divide 48 divided by 6 to get 8."
same "The tolerance is 10 ± 1 seconds." "The tolerance is 10 plus or minus 1 seconds."
same "The room is 3 × 4 meters." "The room is 3 times 4 meters."
same "The ratio is 16:9." "The ratio is 16 to 9."
same "The map scale is 1:25,000." "The map scale is 1 to 25,000."
same "Use ¾ of the bottle." "Use three quarters of the bottle."
same "Dock no. 5 is for pickups." "Dock number 5 is for pickups."

# Certain dates vs ambiguous dates
same "The return window closes on 28/02/2026." "The return window closes on February 28th 2026."
same "Start date is 2027-01-01." "Start date is January 1st 2027."
same "The contract starts 01/01/2027." "The contract starts 1 1 2027."

# Clock time and "no." traps
same "Meet at 9:16." "Meet at nine sixteen."
same "The train leaves at 16:09." "The train leaves at sixteen oh nine."
same "No. I said no." "No. I said no."

# Network addresses, times with seconds, device initials (Issue #10)
same "Gateway is 192.168.1.10." "Gateway is one nine two dot one six eight dot one dot one zero."
same "Starts at 10:30:00." "Starts at 10:30."
same "Clock reads 23:59:10." "Clock reads twenty three fifty nine ten."
same "Alarm at 07:05:09." "Alarm at seven oh five oh nine."
same "Powered over PoE." "Powered over P.O.E."

# Web, mail, file paths
same "Visit www.example.org/help to reset it." "Visit W.W.W. dot example dot org slash help to reset it."
same "Mail desk@kantiai.com today." "Mail desk at kantiai dot com today."
same "The config file is nginx.conf." "The config file is nginx dot C.O.N.F."
same "Edit settings.json now." "Edit settings dot J.S.O.N. now."
same "Open gradium.sh/docs today." "Open gradium dot S.H. slash docs today."
same "Short link bit.ly/abc works." "Short link bit dot L.Y. slash abc works."
same "Send Q4_review_final.pptx now." "Send Q 4 underscore review underscore final dot P.P.T.X. now."

# Dotted dates, date ranges, abbreviations, quote '>' trap
same "Due on 15.11.2026." "Due on November 15th 2026."
same "Event runs 20/11 to 27/11." "Event runs November 20th to November 27th."
same "Valid 01/07 to 30/09." "Valid July 1st to September 30th."
same "Meet on Park Ave. near Oak Rd. and Pine Ln." "Meet on Park Avenue near Oak Road and Pine Lane."
same "See approx. 5 items in dept. 2, fig. 3, Vol. 4, max. 10, Est. 1995." "See approximately 5 items in department 2, figure 3, Volume 4, maximum 10, established 1995."
same "Quoted > hello world." "Quoted hello world."

# Scores, money, units, Roman numerals
same "The home team won 3-2." "The home team won 3 to 2."
same "Total cost was US\$4.2 million." "Total cost was 4.2 million U.S. dollars."
same "Read Chapter IV tonight." "Read Chapter 4 tonight."
same "Henry VIII built the palace." "Henry the eighth built the palace."
same "Download speed is 100 Mbps." "Download speed is 100 megabits per second."
same "The resistor is 100 Ω." "The resistor is 100 ohms."
same "It is 1 ft long." "It is 1 foot long."

# Homographs disambiguated by context (checked against homophones)
same "I will read it." "I will reed it."
same "I read it yesterday." "I red it yesterday."
same "A lead pipe." "A led pipe."
same "He plays bass guitar." "He plays base guitar."
