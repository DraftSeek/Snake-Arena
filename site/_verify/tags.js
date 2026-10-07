// Structural HTML check: strips the regions where angle brackets are data
// rather than markup (comments, <pre>, <script>, <style>) and then walks the
// remaining tags with a stack, so an unclosed <div> is reported instead of
// silently shifting every later sibling.
const fs = require('fs');

const VOID = new Set([
  'area', 'base', 'br', 'col', 'embed', 'hr', 'img', 'input',
  'link', 'meta', 'param', 'source', 'track', 'wbr',
]);

function strip(html) {
  let s = html;
  s = s.replace(/<!--[\s\S]*?-->/g, '');
  s = s.replace(/<script\b[^>]*>[\s\S]*?<\/script>/gi, '');
  s = s.replace(/<style\b[^>]*>[\s\S]*?<\/style>/gi, '');
  s = s.replace(/<pre\b[^>]*>[\s\S]*?<\/pre>/gi, '');
  return s;
}

function check(html) {
  const src = strip(html);
  const stack = [];
  const errors = [];
  const re = /<(\/?)([a-zA-Z][a-zA-Z0-9]*)\b([^>]*)>/g;
  let m;
  while ((m = re.exec(src)) !== null) {
    const closing = m[1] === '/';
    const name = m[2].toLowerCase();
    const attrs = m[3] || '';
    if (VOID.has(name)) {
      if (closing) errors.push('void element </' + name + '> closed explicitly');
      continue;
    }
    if (attrs.trimEnd().endsWith('/')) continue;
    if (!closing) {
      stack.push(name);
    } else {
      if (stack.length === 0) {
        errors.push('</' + name + '> with nothing open');
      } else {
        const top = stack.pop();
        if (top !== name) errors.push('</' + name + '> closes <' + top + '>');
      }
    }
  }
  for (const name of stack) errors.push('<' + name + '> never closed');
  return errors;
}

const file = process.argv[2];
if (!file) {
  console.error('usage: node check_tags.js <file.html>');
  process.exit(2);
}
const errors = check(fs.readFileSync(file, 'utf8'));
if (errors.length === 0) {
  console.log('OK: all tags paired');
} else {
  for (const e of errors) console.log('ERR: ' + e);
  process.exit(1);
}
