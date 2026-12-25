#include "JuceHeader.h"

namespace ScriptCompat
{
	//What JUCE 7's engine did, in JavaScript. Everything is added as not enumerable, so that
	//neither "for (in)" nor the list of a script's own functions shows it.
	static const char* const prelude = R"JS((function () {
var g = globalThis, S = String.prototype, A = Array.prototype;
var nativeReplace = S.replace, nativeSplit = S.split, nativeJoin = A.join;
var nativeParseInt = g.parseInt, nativeParseFloat = g.parseFloat, nativeJsonParse = JSON.parse;

function def (o, n, f) { Object.defineProperty (o, n, { value: f, enumerable: false, configurable: true, writable: true }); }

// Arguments converted as JUCE's var converted them.
function str (v) { return v === undefined || v === null ? '' : typeof v === 'boolean' ? (v ? '1' : '0') : String (v); }
function int (v) { var n = typeof v === 'string' ? nativeParseInt (v, 10) : Number (v); return n ? n | 0 : 0; }
function num (v)
{
    if (typeof v === 'number') return v;
    var n = typeof v === 'string' ? nativeParseFloat (v) : v === undefined || v === null ? 0 : Number (v);
    return n !== n ? 0 : n;
}

function escaped (s) { return nativeReplace.call (s, /[.*+?^${}()|[\]\\]/g, '\\$&'); }

function replaceAll (find, put, ignoreCase)
{
    var s = String (this), f = str (find), p = str (put);
    if (f === '') return s;
    return nativeReplace.call (s, new RegExp (escaped (f), int (ignoreCase) ? 'gi' : 'g'), function () { return p; });
}

def (S, 'replace', function (find, put, ignoreCase)
{
    if (find instanceof RegExp || typeof put === 'function') return nativeReplace.call (this, find, put);
    return replaceAll.call (this, find, put, ignoreCase);
});
def (S, 'replaceCharacters', function (find, put) { return replaceAll.call (this, find, put, 0); });
def (S, 'split', function (separator, limit)
{
    if (separator instanceof RegExp) return nativeSplit.call (this, separator, limit);
    var s = String (this), c = Array.from (str (separator))[0];
    if (c === undefined) return Array.from (s);
    return s === '' ? [] : nativeSplit.call (s, c);   // only the first character separates
});
def (S, 'contains', function (s) { return String (this).indexOf (str (s)) >= 0; });
def (S, 'retainCharacters', function (keep)
{
    var k = str (keep);
    return Array.from (String (this)).filter (function (c) { return k.indexOf (c) >= 0; }).join ('');
});
def (S, 'matches', function (wildcard, ignoreCase)
{
    var pattern = Array.from (str (wildcard)).map (function (c) { return c === '*' ? '[\\s\\S]*' : c === '?' ? '[\\s\\S]' : escaped (c); });
    return new RegExp ('^' + nativeJoin.call (pattern, '') + '$', int (ignoreCase) ? 'i' : '').test (this);
});
def (S, 'getFloat', function () { return Math.fround (num (String (this))); });
def (S, 'getInt', function () { return int (String (this)); });
// As C++ streams print a float: six significant digits without a number of places,
// and halves to the even digit with one.
function sixDigits (v)
{
    if (v === 0 || ! isFinite (v)) return v === 0 ? (1 / v < 0 ? '-0' : '0') : v > 0 ? 'inf' : v < 0 ? '-inf' : 'nan';
    var parts = v.toExponential (5).split ('e'), exponent = Number (parts[1]);
    var trimmed = function (t) { return t.indexOf ('.') < 0 ? t : nativeReplace.call (nativeReplace.call (t, /0+$/, ''), /\.$/, ''); };
    if (exponent >= -4 && exponent < 6) return trimmed (fixed (v, 5 - exponent));
    var digits = Math.abs (exponent);
    return trimmed (parts[0]) + (exponent < 0 ? 'e-' : 'e+') + (digits < 10 ? '0' : '') + digits;
}
function fixed (v, places)
{
    var twice = v * Math.pow (2, places + 1);
    if (Number.isInteger (twice) && Math.abs (twice % 2) === 1)     // exactly between two results
    {
        var scale = Math.pow (10, places), low = Math.floor (v * scale);
        var even = (low % 2 === 0 ? low : low + 1) / scale;
        return (v < 0 && even === 0 ? '-' : '') + even.toFixed (places);
    }
    return v.toFixed (places);
}
function everyDigit (v)       // of a whole number too large for toFixed
{
    var sign = v < 0 ? '-' : '', halved = 0;
    v = Math.abs (v);
    while (v >= 9007199254740992) { v /= 2; ++halved; }
    var digits = Array.from (String (v)).reverse().map (Number);
    while (halved-- > 0)
    {
        var carry = 0;
        for (var i = 0; i < digits.length; ++i) { var x = digits[i] * 2 + carry; digits[i] = x % 10; carry = x > 9 ? 1 : 0; }
        if (carry) digits.push (1);
    }
    return sign + nativeJoin.call (digits.reverse(), '');
}
def (S, 'fromFloat', function (value, places)
{
    if (arguments.length < 1) return '0';
    var v = num (value), d = int (places);
    if (d <= 0) return sixDigits (v);
    d = Math.min (d, 100);
    // toFixed gives up at 1e21; C++ writes every digit.
    if (Math.abs (v) >= 1e21 && isFinite (v)) return everyDigit (v) + '.' + '0'.repeat (d);
    return fixed (v, d);
});

function indexIn (array, value, from)
{
    var n = array.length, i = int (from);
    if (i < 0) i = Math.max (0, n + i);
    for (; i < n; ++i)
        if (array[i] == value) return i;
    return -1;
}

def (A, 'indexOf', function (value, from) { return indexIn (this, value, from); });
def (A, 'contains', function (value) { return indexIn (this, value, 0) >= 0; });
def (A, 'remove', function (value)
{
    for (var i = this.length; --i >= 0;)
        if (this[i] == value) this.splice (i, 1);
});
def (A, 'join', function (separator) { return nativeJoin.call (this, separator === undefined ? '' : separator); });
def (A, 'toString', function () { return nativeJoin.call (this, ','); });

function deepCopy (v, seen)
{
    if (v instanceof String || v instanceof Number || v instanceof Boolean) return v.valueOf();
    if (v === null || typeof v !== 'object') return v;
    if (seen.has (v)) return seen.get (v);
    var copy = Array.isArray (v) ? [] : {};
    seen.set (v, copy);
    Object.keys (v).forEach (function (k) { copy[k] = deepCopy (v[k], seen); });
    return copy;
}

def (Object.prototype, 'clone', function () { return deepCopy (this, new Map()); });
def (Object.prototype, 'dump', function () {});     // only ever printed to a debugger

def (Math, 'lerp', function (x, a, b) { return num (a) + (num (b) - num (a)) * num (x); });
def (Math, 'sqr', function (x) { return num (x) * num (x); });
def (Math, 'toDegrees', function (x) { return num (x) * (180 / Math.PI); });
def (Math, 'toRadians', function (x) { return num (x) * (Math.PI / 180); });
def (Math, 'range', function (v, low, high) { return num (v) < num (low) ? num (low) : num (high) < num (v) ? num (high) : num (v); });
def (Math, 'randInt', function (a, b) { var low = int (a), high = int (b); return high > low ? low + Math.floor (Math.random() * (high - low)) : low; });
def (Math, 'round', function (x)     // halves go to the even number
{
    var n = num (x);
    if (! isFinite (n)) return n;
    var f = Math.floor (n), d = n - f;
    return d > 0.5 ? f + 1 : d < 0.5 ? f : (f % 2 === 0 ? f : f + 1);
});

function parseWhole (s, radix)       // "0x1f" is hexadecimal and "010" octal
{
    if (radix !== undefined) return nativeParseInt (s, radix);
    var t = str (s).trim();
    if (t.charAt (0) === '0')
    {
        var hex = t.charAt (1) === 'x';
        var digits = (hex ? t.slice (2).match (/^[0-9a-fA-F]*/) : t.match (/^[0-7]*/))[0];
        return digits ? nativeParseInt (digits, hex ? 16 : 8) : 0;
    }
    var n = nativeParseInt (t, 10);
    return n ? n : 0;
}

def (g, 'parseInt', parseWhole);
def (g, 'parseFloat', function (s) { return num (s); });
def (g, 'Integer', { parseInt: parseWhole, toHexString: function (v) { return (int (v) >>> 0).toString (16); } });
def (g, 'charToInt', function (s) { var t = str (s); return t.length ? t.codePointAt (0) : 0; });
def (g, 'trace', function () {});    // only ever printed to a debugger
def (g, 'exec', function (code) { (0, eval) (str (code)); });
def (JSON, 'parse', function (text, reviver)     // bad text gives nothing, not an error
{
    try { return nativeJsonParse (text, reviver); }
    catch (e) { return null; }
});
})();
)JS";

	juce::Result install(juce::JavascriptEngine& engine)
	{
		const juce::Result result = engine.execute(prelude);
		jassert(result.wasOk());
		return result;
	}
}
