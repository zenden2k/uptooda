# Parsing and regular expressions

## SimpleXml

| Method | Return type | Details |
| --- | --- | --- |
| `SimpleXml()` | `SimpleXml` | Constructs an instance. |
| `LoadFromFile(fileName: string)` | `bool` |  |
| `LoadFromString(string: string)` | `bool` |  |
| `SaveToFile(fileName: string)` | `bool` |  |
| `ToString()` | `string` |  |
| `GetRoot(name: string, create: bool)` | `SimpleXmlNode` | Pass `true` to create the requested root if needed. |

## SimpleXmlNode

| Method | Return type | Details |
| --- | --- | --- |
| `SimpleXmlNode()` | `SimpleXmlNode` | Constructs an instance. |
| `Attribute(name: string)` | `string` |  |
| `AttributeInt(name: string)` | `integer` |  |
| `AttributeBool(name: string)` | `bool` |  |
| `Name()` | `string` |  |
| `Text()` | `string` |  |
| `CreateChild(name: string)` | `SimpleXmlNode` |  |
| `GetChild(name: string, create: bool)` | `SimpleXmlNode` | Pass `true` to create a missing child. |
| `SetAttribute(name: string, value: string)` | `void` |  |
| `SetAttributeInt(name: string, value: integer)` | `void` |  |
| `SetAttributeBool(name: string, value: bool)` | `void` |  |
| `SetText(value: string)` | `void` |  |
| `IsNull()` | `bool` |  |
| `DeleteChilds()` | `void` |  |
| `GetChildCount()` | `integer` | Slow function (it iterates over children) |
| `GetChildByIndex(index: integer)` | `SimpleXmlNode` | Slow function (it iterates over children) |
| `GetAttributeCount()` | `integer` |  |
| `each(callback: function(index: integer, child: SimpleXmlNode): bool)` | `SimpleXmlNode` | The callback receives a zero-based index and a child node. Return `true` to stop. Returns the current node.<br>**Since** 1.3.2 |
| `Each(callback: function(index: integer, child: SimpleXmlNode): bool)` | `SimpleXmlNode` | Compatibility alias for `each`.<br>**Since** 1.3.2 |
| `GetChildren(name: string)` | `array<SimpleXmlNode>` | Returns matching children in an array of XML nodes.<br>**Since** 1.3.2 |

## Document

**Since** 1.3.2 build 4451

| Method | Return type | Details |
| --- | --- | --- |
| `Document()` | `Document` | Constructs an instance. |
| `Document(html: string)` | `Document` | Parses an HTML string. |
| `find(aSelector: string)` | `Selection` |  |

## Selection

| Method | Return type | Details |
| --- | --- | --- |
| `Selection()` | `Selection` | Constructs an instance. |
| `find(aSelector: string)` | `Selection` |  |
| `at(i: integer)` | `Node` | Returns the node at the zero-based index. Call `valid()` on the returned wrapper. |
| `size()` | `integer` | Number of matching nodes. Alias for `length`. |
| `length()` | `integer` |  |
| `text()` | `string` |  |
| `ownText()` | `string` |  |
| `tagName()` | `string` |  |
| `each(callback: function(index: integer, node: Node): bool)` | `Selection` | The callback receives a zero-based index and a `Node`. Return `true` to stop. Returns the current selection. |
| `attr(key: string)` | `string` |  |
| `attribute(key: string)` | `string` |  |

## Node

| Method | Return type | Details |
| --- | --- | --- |
| `Node()` | `Node` | Constructs an instance. |
| `valid()` | `bool` |  |
| `parent()` | `Node` |  |
| `next()` | `Node` |  |
| `prev()` | `Node` |  |
| `childAt(i: integer)` | `Node` |  |
| `childCount()` | `integer` |  |
| `attr(key: string)` | `string` |  |
| `attribute(key: string)` | `string` |  |
| `text()` | `string` |  |
| `ownText()` | `string` |  |
| `tagName()` | `string` |  |
| `find(aSelector: string)` | `Selection` |  |

## RegularExpression

Create a compiled expression with [`CRegExp`](globals.md#data-and-strings). Offsets refer to bytes in the UTF-8 input.

| Method | Return type | Details |
| --- | --- | --- |
| `RegularExpression()` | `RegularExpression` | Creates an uninitialized wrapper. Use `CRegExp` to construct a usable expression. |
| `search(stuff: string)` | `bool` |  |
| `findAll(text: string)` | `array<array<string>> or null` | Returns an array of matches, where each match is an array containing the complete match and its captures. Returns `null` on a PCRE exception. |
| `match(stuff: string)` | `bool` |  |
| `searchWithOffset(stuff: string, OffSet: integer)` | `bool` |  |
| `getMatch(pos: integer)` | `string` |  |
| `replace(piece: string, with: string)` | `string` |  |
| `matched()` | `bool` |  |
| `matchesCount()` | `integer` |  |
| `getSubStrings()` | `array<string> or null` | Returns the match substrings, or `null` if unavailable. |
| `split(text: string)` | `array<string> or null` | Splits text on matches. A PCRE error returns `null`. |
| `splitWithLimitOffset(text: string, limit: integer, startOffset: integer)` | `array<string> or null` |  |
| `splitWithLimitStartEndOffset(text: string, limit: integer, startOffset: integer, endOffset: integer)` | `array<string> or null` |  |
| `getMatchStart(pos: integer)` | `integer` |  |
| `getMatchEnd(pos: integer)` | `integer` |  |
| `getEntireMatchStart()` | `integer` |  |
| `getEntireMatchEnd()` | `integer` |  |
