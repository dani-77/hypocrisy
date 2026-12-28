.pragma library
// The launcher's calculator, from pmMac. It parses the text itself, without
// eval. Takes a decimal comma or point, x, ×, ÷, ^, √, % for percent, pi, e and
// the functions below. Angles are in radians.

const functions = {
    sqrt: Math.sqrt, sin: Math.sin, cos: Math.cos, tan: Math.tan,
    log: Math.log10, ln: Math.log, abs: Math.abs, round: Math.round
};
const constants = { pi: Math.PI, "π": Math.PI, e: Math.E };
const symbols = { "−": "-", "×": "*", "÷": "/" };

function tokenize(text) {
    // "1.234,5": which one is the decimal mark?
    if (/\d[.,]\d{3}[.,]/.test(text))
        return null;
    const tokens = [];
    for (let i = 0; i < text.length;) {
        const rest = text.slice(i);
        const match = /^(?:\s+|\d+(?:[.,]\d+)?|[.,]\d+|[a-zπ]+|[-−+*×/÷^%()√])/i.exec(rest);
        if (!match)
            return null;
        const part = match[0];
        i += part.length;
        if (/^\s/.test(part))
            continue;
        const word = part.toLowerCase();
        if (/^[.,\d]/.test(part))
            tokens.push(parseFloat(part.replace(",", ".")));
        else if (word === "x")
            tokens.push("*");
        else if (constants.hasOwnProperty(word))
            tokens.push(constants[word]);
        else if (functions.hasOwnProperty(word) || !/^[a-z]/.test(word))
            tokens.push(symbols[word] ?? word);
        else
            return null;
    }
    return tokens;
}

// The result, or null when the text is not a calculation.
function evaluate(text) {
    const tokens = tokenize(text);
    if (!tokens)
        return null;
    let position = 0;
    // A number or a constant alone is not a calculation: "e" looks for programs.
    let operations = 0;

    function take(token) {
        if (tokens[position] !== token)
            return false;
        ++position;
        return true;
    }
    function operator(token) {
        if (!take(token))
            return false;
        ++operations;
        return true;
    }
    function sum() {
        let value = product();
        for (;;) {
            if (operator("+"))
                value += product();
            else if (operator("-"))
                value -= product();
            else
                return value;
        }
    }
    function product() {
        let value = signed();
        for (;;) {
            if (operator("*"))
                value *= signed();
            else if (operator("/"))
                value /= signed();
            else
                return value;
        }
    }
    // Below the power: -2^2 is -4.
    function signed() {
        if (take("-"))
            return -signed();
        if (take("+"))
            return signed();
        return power();
    }
    function power() {
        const base = percent();
        return operator("^") ? Math.pow(base, signed()) : base;
    }
    function percent() {
        let value = primary();
        while (operator("%"))
            value /= 100;
        return value;
    }
    function group() {
        if (!take("("))
            throw new Error("expected (");
        const value = sum();
        if (!take(")"))
            throw new Error("expected )");
        return value;
    }
    function primary() {
        const token = tokens[position];
        if (typeof token === "number") {
            ++position;
            return token;
        }
        if (operator("√"))
            return Math.sqrt(primary());
        if (functions.hasOwnProperty(token)) {
            ++position;
            ++operations;
            return functions[token](group());
        }
        return group();
    }

    try {
        const value = sum();
        return position === tokens.length && operations > 0 && isFinite(value) ? value : null;
    } catch (error) {
        return null;
    }
}

// Without the noise of binary fractions: 0.1 + 0.2 is 0.3.
function format(value, decimalPoint) {
    return String(Number(value.toPrecision(12))).replace(".", decimalPoint);
}
