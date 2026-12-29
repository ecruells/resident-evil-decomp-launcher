The sources of the 8x8 Unicode bitmap font (FONT8U.WEBP + .JSON), which the game's
PrintText8x8U draws translated 8x8 text with. tools/gen_font8u.py builds the
font from them; they are not shipped as they are.

fontus_style.txt    The glyphs drawn for this font in the style of the game's own
                    8x8 cells (FONTUS.TIM): ASCII, which is the sheet's, Latin,
                    Greek, Cyrillic, punctuation, arrows. Edit glyphs here.

unscii-8.hex        unscii 8x8 by viznut (http://viznut.fi/unscii/), public
                    domain. Block elements and geometric shapes (softened by the
                    script); also the list of characters the font covers.

misaki_gothic.bdf   Misaki Gothic 8x8 by Num Kadoma
                    (https://littlelimit.net/misaki.htm), 2021-05-05. Hiragana,
                    katakana, CJK punctuation, softened by the script. Licence in
                    misaki_LICENSE.txt: free software, unlimited permission to
                    use, copy and distribute, modified or not, commercially or
                    not, without warranty.
