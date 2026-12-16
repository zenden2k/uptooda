#include "GumboDocument.h"

namespace ScriptAPI {

Document::Document() : doc_(new CDocument()) {
}

Document::Document(const std::string& text) : doc_(new CDocument()) {
    doc_->parse(text);
}

CSelection Document::find(const std::string& aSelector) {
    return doc_->find(aSelector);
}

void RegisterGumboClasses(Sqrat::SqratVM& vm) {
    using namespace Sqrat;
    Sqrat::RootTable& root = vm.GetRootTable();
    /** @squirrel Document */
    root.Bind("Document",
              Class<Document>(vm.GetVM(), "Document")
                  /** @squirrel Document() */
                  .Ctor()
                  /** @squirrel Document(string) */
                  .Ctor<const std::string&>()
                  /** @squirrel Document.find */
                  .Func("find", &Document::find));

    /** @squirrel Selection */
    /** @squirrel Selection() */
    root.Bind("Selection",
              Class<CSelection>(vm.GetVM(), "Selection")
                  /** @squirrel Selection.find */
                  .Func("find", &CSelection::find)
                  /** @squirrel Selection.at */
                  .Func("at", &CSelection::nodeAt)
                  /** @squirrel Selection.size */
                  .Func("size", &CSelection::length)
                  /** @squirrel Selection.length */
                  .Func("length", &CSelection::length)
                  /** @squirrel Selection.text */
                  .Func("text", &CSelection::text)
                  /** @squirrel Selection.ownText */
                  .Func("ownText", &CSelection::ownText)
                  /** @squirrel Selection.tagName */
                  .Func("tagName", &CSelection::tagName)
                  /** @squirrel Selection.each */
                  .Func("each", &CSelection::squirrelEach)
                  /** @squirrel Selection.attr */
                  .Func("attr", &CSelection::attribute)
                  /** @squirrel Selection.attribute */
                  .Func("attribute", &CSelection::attribute));

    /** @squirrel Node */
    /** @squirrel Node() */
    root.Bind("Node",
              Class<CNode>(vm.GetVM(), "Node")
                  /** @squirrel Node.valid */
                  .Func("valid", &CNode::valid)
                  /** @squirrel Node.parent */
                  .Func("parent", &CNode::parent)
                  /** @squirrel Node.next */
                  .Func("next", &CNode::nextSibling)
                  /** @squirrel Node.prev */
                  .Func("prev", &CNode::prevSibling)
                  /** @squirrel Node.childAt */
                  .Func("childAt", &CNode::childAt)
                  /** @squirrel Node.childCount */
                  .Func("childCount", &CNode::childNum)
                  /** @squirrel Node.attr */
                  .Func("attr", &CNode::attribute)
                  /** @squirrel Node.attribute */
                  .Func("attribute", &CNode::attribute)
                  /** @squirrel Node.text */
                  .Func("text", &CNode::text)
                  /** @squirrel Node.ownText */
                  .Func("ownText", &CNode::ownText)
                  /** @squirrel Node.tagName */
                  .Func("tagName", &CNode::tag)
                  /** @squirrel Node.find */
                  .Func("find", &CNode::find));
}
}
