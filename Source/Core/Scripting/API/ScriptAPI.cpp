/*

    Uptooda - free application for uploading images/files to the Internet

    Copyright 2007-2025 Sergey Svistunov (zenden2k@gmail.com)

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

*/

#include "ScriptAPI.h"

#include "RegularExpression.h"
#include "Process.h"
#include "GumboBingings/GumboDocument.h"
#ifdef _WIN32
//#if defined(IU_WTL) && !defined(IU_NOWEBBROWSER)
#include "WebBrowser.h"
#include "WebBrowserPrivateBase.h"
#endif

#include "Core/Network/NetworkClient.h"
#include "Core/Utils/SimpleXml.h"
#include "Core/Upload/UploadEngine.h"
#include "Core/Upload/FolderList.h"
#include "Core/Scripting/Squirrelnc.h"
#include "Core/Upload/ServerSync.h"
#include "Core/Scripting/Squirrelnc.h"
#include "WebServer.h"

#include <set>
#include <unordered_map>


#ifndef _WIN32
#include <unistd.h>
#endif

namespace ScriptAPI {;

std::unordered_map<HSQUIRRELVM, std::string> squirrelOutput;
std::mutex squirrelOutputMutex;
std::unordered_map<HSQUIRRELVM, PrintCallback> printCallbacks;
std::mutex printCallbacksMutex;
std::unordered_map<HSQUIRRELVM, std::string> scriptNames;
std::mutex scriptNamesMutex;
std::unordered_map<HSQUIRRELVM, std::string> currentTopLevelFileName;
std::mutex currentTopLevelFileNameMutex;

#ifndef _MSC_VER
int _vscprintf(const char * format, va_list pargs) {
    int retval;
    va_list argcopy;
    va_copy(argcopy, pargs);
    retval = vsnprintf(NULL, 0, format, argcopy);
    va_end(argcopy);
    return retval;
}
#endif
void printFunc(HSQUIRRELVM v, const SQChar* s, ...)
{
    std::lock_guard<std::mutex> lock(squirrelOutputMutex);
    va_list vl;
    va_start(vl, s);
    int len = /*1024; /*/ _vscprintf(s, vl) + 1;
    auto buffer = std::make_unique<char[]>(len + 1);
    vsnprintf(buffer.get(), len, s, vl);
    va_end(vl);
    squirrelOutput[v] += buffer.get();
}

void RegisterConstants(Sqrat::SqratVM& vm) {
    using namespace Sqrat;

    ConstTable(vm.GetVM()).Enum("ResultCode", Enumeration(vm.GetVM()).
        Const("FatalError", static_cast<int>(ResultCode::FatalError)).
        Const("TryAgain", static_cast<int>(ResultCode::TryAgain)).
        Const("FatalServerError", static_cast<int>(ResultCode::FatalServerError)).
        Const("Failure", static_cast<int>(ResultCode::Failure)).
        Const("Success", static_cast<int>(ResultCode::Success))
    );
}

void RegisterNetworkClientClass(Sqrat::SqratVM& vm) {
    using namespace Sqrat;
    /** @squirrel NetworkClient */
    vm.GetRootTable().Bind("NetworkClient",
                           Class<INetworkClient>(vm.GetVM(), "NetworkClient")
                               /** @squirrel NetworkClient.doGet */
                               .Func("doGet", &INetworkClient::doGet)
                               /** @squirrel NetworkClient.responseBody */
                               .Func("responseBody", &INetworkClient::responseBody)
                               /** @squirrel NetworkClient.responseCode */
                               .Func("responseCode", &INetworkClient::responseCode)
                               /** @squirrel NetworkClient.setUrl */
                               .Func("setUrl", &INetworkClient::setUrl)
                               /** @squirrel NetworkClient.doPost */
                               .Func("doPost", &INetworkClient::doPost)
                               /** @squirrel NetworkClient.addQueryHeader */
                               .Func("addQueryHeader", &INetworkClient::addQueryHeader)
                               /** @squirrel NetworkClient.addQueryParam */
                               .Func("addQueryParam", &INetworkClient::addQueryParam)
                               /** @squirrel NetworkClient.addQueryParamFile */
                               .Func("addQueryParamFile", &INetworkClient::addQueryParamFile)
                               /** @squirrel NetworkClient.addPostField */
                               .Func("addPostField", &INetworkClient::addPostField)
                               /** @squirrel NetworkClient.addPostFieldFile */
                               .Func("addPostFieldFile", &INetworkClient::addPostFieldFile)
                               /** @squirrel NetworkClient.responseHeaderCount */
                               .Func("responseHeaderCount", &INetworkClient::responseHeaderCount)
                               /** @squirrel NetworkClient.urlEncode */
                               .Func("urlEncode", &INetworkClient::urlEncode)
                               /** @squirrel NetworkClient.urlDecode */
                               .Func("urlDecode", &INetworkClient::urlDecode)
                               /** @squirrel NetworkClient.errorString */
                               .Func("errorString", &INetworkClient::errorString)
                               /** @squirrel NetworkClient.doUpload */
                               .Func("doUpload", &INetworkClient::doUpload)
                               /** @squirrel NetworkClient.setMethod */
                               .Func("setMethod", &INetworkClient::setMethod)
                               /** @squirrel NetworkClient.setCurlOption */
                               .Func("setCurlOption", &INetworkClient::setCurlOption)
                               /** @squirrel NetworkClient.setCurlOptionInt */
                               .Func("setCurlOptionInt", &INetworkClient::setCurlOptionInt)
                               /** @squirrel NetworkClient.doUploadMultipartData */
                               .Func("doUploadMultipartData", &INetworkClient::doUploadMultipartData)
                               /** @squirrel NetworkClient.enableResponseCodeChecking */
                               .Func("enableResponseCodeChecking", &INetworkClient::enableResponseCodeChecking)
                               /** @squirrel NetworkClient.setChunkSize */
                               .Func("setChunkSize", &INetworkClient::setChunkSize)
                               /** @squirrel NetworkClient.setChunkOffset */
                               .Func("setChunkOffset", &INetworkClient::setChunkOffset)
                               /** @squirrel NetworkClient.setUserAgent */
                               .Func("setUserAgent", &INetworkClient::setUserAgent)
                               /** @squirrel NetworkClient.responseHeaderText */
                               .Func("responseHeaderText", &INetworkClient::responseHeaderText)
                               /** @squirrel NetworkClient.responseHeaderByName */
                               .Func("responseHeaderByName", &INetworkClient::responseHeaderByName)
                               /** @squirrel NetworkClient.getCurlInfoString */
                               .Func("getCurlInfoString", &INetworkClient::getCurlInfoString)
                               /** @squirrel NetworkClient.getCurlInfoInt */
                               .Func("getCurlInfoInt", &INetworkClient::getCurlInfoInt)
                               /** @squirrel NetworkClient.getCurlInfoDouble */
                               .Func("getCurlInfoDouble", &INetworkClient::getCurlInfoDouble)
                               /** @squirrel NetworkClient.getCurlResult */
                               .Func("getCurlResult", &INetworkClient::getCurlResult)
                               /** @squirrel NetworkClient.getCurlResultString */
                               .Func("getCurlResultString", &INetworkClient::getCurlResultString)
                               /** @squirrel NetworkClient.setReferer */
                               .Func("setReferer", &INetworkClient::setReferer)
                               /** @squirrel NetworkClient.setUploadAction */
                               .Func("setUploadAction", &INetworkClient::setUploadAction));
}

namespace SimpleXmlExtend
{
SimpleXmlNode& Each(SimpleXmlNode* pthis, Sqrat::Function callback) {
    pthis->each([&callback](int i, SimpleXmlNode& child) {
        Sqrat::SharedPtr<bool> res = callback.Evaluate<bool>(i, child);

        if (!!res && *res) {
            return true;
        }
        i++;
        return false;
    });

    return *pthis;
}

Sqrat::Array GetChildren(SimpleXmlNode* pthis, const std::string& name) {
    std::vector<SimpleXmlNode> childs;
    pthis->GetChilds(name, childs);
    Sqrat::Array res(GetCurrentThreadVM(), childs.size());
    res.Resize(childs.size());
    int i = 0;
    for (auto& child : childs) {
        res.SetValue(i++, child);
    }
    return res;
}

};

void RegisterSimpleXmlClass(Sqrat::SqratVM& vm) {
    using namespace Sqrat;
    /** @squirrel SimpleXml */
    /** @squirrel SimpleXml() */
    vm.GetRootTable().Bind("SimpleXml",
                           Class<SimpleXml>(vm.GetVM(), "SimpleXml")
                               /** @squirrel SimpleXml.LoadFromFile */
                               .Func("LoadFromFile", &SimpleXml::LoadFromFile)
                               /** @squirrel SimpleXml.LoadFromString */
                               .Func("LoadFromString", &SimpleXml::LoadFromString)
                               /** @squirrel SimpleXml.SaveToFile */
                               .Func("SaveToFile", &SimpleXml::SaveToFile)
                               /** @squirrel SimpleXml.ToString */
                               .Func("ToString", &SimpleXml::ToString)
                               /** @squirrel SimpleXml.GetRoot */
                               .Func("GetRoot", &SimpleXml::getRoot));

    /** @squirrel SimpleXmlNode */
    /** @squirrel SimpleXmlNode() */
    vm.GetRootTable().Bind("SimpleXmlNode",
                           Class<SimpleXmlNode>(vm.GetVM(), "SimpleXmlNode")
                               /** @squirrel SimpleXmlNode.Attribute */
                               .Func("Attribute", &SimpleXmlNode::Attribute)
                               /** @squirrel SimpleXmlNode.AttributeInt */
                               .Func("AttributeInt", &SimpleXmlNode::AttributeInt)
                               /** @squirrel SimpleXmlNode.AttributeBool */
                               .Func("AttributeBool", &SimpleXmlNode::AttributeBool)
                               /** @squirrel SimpleXmlNode.Name */
                               .Func("Name", &SimpleXmlNode::Name)
                               /** @squirrel SimpleXmlNode.Text */
                               .Func("Text", &SimpleXmlNode::Text)
                               /** @squirrel SimpleXmlNode.CreateChild */
                               .Func("CreateChild", &SimpleXmlNode::CreateChild)
                               /** @squirrel SimpleXmlNode.GetChild */
                               .Func("GetChild", &SimpleXmlNode::GetChild)
                               /** @squirrel SimpleXmlNode.SetAttribute */
                               .Func("SetAttribute", &SimpleXmlNode::SetAttributeString)
                               /** @squirrel SimpleXmlNode.SetAttributeInt */
                               .Func("SetAttributeInt", &SimpleXmlNode::SetAttributeInt)
                               /** @squirrel SimpleXmlNode.SetAttributeBool */
                               .Func("SetAttributeBool", &SimpleXmlNode::SetAttributeBool)
                               /** @squirrel SimpleXmlNode.SetText */
                               .Func("SetText", &SimpleXmlNode::SetText)
                               /** @squirrel SimpleXmlNode.IsNull */
                               .Func("IsNull", &SimpleXmlNode::IsNull)
                               /** @squirrel SimpleXmlNode.DeleteChilds */
                               .Func("DeleteChilds", &SimpleXmlNode::DeleteChilds)
                               /** @squirrel SimpleXmlNode.GetChildCount */
                               .Func("GetChildCount", &SimpleXmlNode::GetChildCount)
                               /** @squirrel SimpleXmlNode.GetChildByIndex */
                               .Func("GetChildByIndex", &SimpleXmlNode::GetChildByIndex)
                               /** @squirrel SimpleXmlNode.GetAttributeCount */
                               .Func("GetAttributeCount", &SimpleXmlNode::GetAttributeCount)
                               /** @squirrel SimpleXmlNode.each */
                               .GlobalFunc("each", SimpleXmlExtend::Each)
                               /** @squirrel SimpleXmlNode.Each */
                               .GlobalFunc("Each", SimpleXmlExtend::Each)
                               /** @squirrel SimpleXmlNode.GetChildren */
                               .GlobalFunc("GetChildren", SimpleXmlExtend::GetChildren));
}

void RegisterUploadClasses(Sqrat::SqratVM& vm) {
    using namespace Sqrat;
    RootTable& root = vm.GetRootTable();
    /** @squirrel CFolderItem */
    /** @squirrel CFolderItem() */
    root.Bind("CFolderItem",
              Class<CFolderItem>(vm.GetVM(), "CFolderItem")
                  /** @squirrel CFolderItem.getId */
                  .Func("getId", &CFolderItem::getId)
                  /** @squirrel CFolderItem.getParentId */
                  .Func("getParentId", &CFolderItem::getParentId)
                  /** @squirrel CFolderItem.getSummary */
                  .Func("getSummary", &CFolderItem::getSummary)
                  /** @squirrel CFolderItem.getTitle */
                  .Func("getTitle", &CFolderItem::getTitle)
                  /** @squirrel CFolderItem.setId */
                  .Func("setId", &CFolderItem::setId)
                  /** @squirrel CFolderItem.setParentId */
                  .Func("setParentId", &CFolderItem::setParentId)
                  /** @squirrel CFolderItem.setSummary */
                  .Func("setSummary", &CFolderItem::setSummary)
                  /** @squirrel CFolderItem.setTitle */
                  .Func("setTitle", &CFolderItem::setTitle)
                  /** @squirrel CFolderItem.getAccessType */
                  .Func("getAccessType", &CFolderItem::getAccessType)
                  /** @squirrel CFolderItem.setAccessType */
                  .Func("setAccessType", &CFolderItem::setAccessType)
                  /** @squirrel CFolderItem.setItemCount */
                  .Func("setItemCount", &CFolderItem::setItemCount)
                  /** @squirrel CFolderItem.setViewUrl */
                  .Func("setViewUrl", &CFolderItem::setViewUrl)
                  /** @squirrel CFolderItem.getItemCount */
                  .Func("getItemCount", &CFolderItem::getItemCount));

    /** @squirrel CIUUploadParams */
    /** @squirrel CIUUploadParams() */
    root.Bind("CIUUploadParams",
              Class<UploadParams>(vm.GetVM(), "CIUUploadParams")
                  /** @squirrel CIUUploadParams.getFolderID */
                  .Func("getFolderID", &UploadParams::getFolderID)
                  /** @squirrel CIUUploadParams.getFolder */
                  .Func("getFolder", &UploadParams::getFolder)
                  /** @squirrel CIUUploadParams.setDirectUrl */
                  .Func("setDirectUrl", &UploadParams::setDirectUrl)
                  /** @squirrel CIUUploadParams.getDirectUrl */
                  .Func("getDirectUrl", &UploadParams::getDirectUrl)
                  /** @squirrel CIUUploadParams.setThumbUrl */
                  .Func("setThumbUrl", &UploadParams::setThumbUrl)
                  /** @squirrel CIUUploadParams.getThumbUrl */
                  .Func("getThumbUrl", &UploadParams::getThumbUrl)
                  /** @squirrel CIUUploadParams.setViewUrl */
                  .Func("setViewUrl", &UploadParams::setViewUrl)
                  /** @squirrel CIUUploadParams.getViewUrl */
                  .Func("getViewUrl", &UploadParams::getViewUrl)
                  /** @squirrel CIUUploadParams.setDeleteUrl */
                  .Func("setDeleteUrl", &UploadParams::setDeleteUrl)
                  /** @squirrel CIUUploadParams.getDeleteUrl */
                  .Func("getDeleteUrl", &UploadParams::getDeleteUrl)
                  /** @squirrel CIUUploadParams.setEditUrl */
                  .Func("setEditUrl", &UploadParams::setEditUrl)
                  /** @squirrel CIUUploadParams.getEditUrl */
                  .Func("getEditUrl", &UploadParams::getEditUrl)
                  /** @squirrel CIUUploadParams.getServerFileName */
                  .Func("getServerFileName", &UploadParams::getServerFileName)
                  /** @squirrel CIUUploadParams.getTask */
                  .Func("getTask", &UploadParams::getTask)
                  .
              // Func("getFileTask", &UploadParams::getFileTask).
              // Func("getUrlShorteningTask", &UploadParams::getUrlShorteningTask).
              /** @squirrel CIUUploadParams.getParam */
              Func("getParam", &UploadParams::getParam));

    /** @squirrel CFolderList */
    /** @squirrel CFolderList() */
    root.Bind("CFolderList",
              Class<CFolderList>(vm.GetVM(), "CFolderList")
                  /** @squirrel CFolderList.AddFolder */
                  .Func("AddFolder", &CFolderList::AddFolder)
                  /** @squirrel CFolderList.AddFolderItem */
                  .Func("AddFolderItem", &CFolderList::AddFolderItem)
                  /** @squirrel CFolderList.GetCount */
                  .Func("GetCount", &CFolderList::GetCount)
                  /** @squirrel CFolderList.setParentFolder */
                  .Func("setParentFolder", &CFolderList::setParentFolder)
                  /** @squirrel CFolderList.parentFolder */
                  .Func("parentFolder", &CFolderList::parentFolder));


    /** @squirrel ServerSettingsStruct */
    /** @squirrel ServerSettingsStruct() */
    root.Bind("ServerSettingsStruct",
              Class<ServerSettingsStruct>(vm.GetVM(), "ServerSettingsStruct")
                  /** @squirrel ServerSettingsStruct.setParam */
                  .Func("setParam", &ServerSettingsStruct::setParam)
                  /** @squirrel ServerSettingsStruct.getParam */
                  .Func("getParam", &ServerSettingsStruct::getParam));

    /** @squirrel ThreadSync */
    Class<ThreadSync> threadSyncClass(vm.GetVM(), "ThreadSync");
    /** @squirrel ThreadSync.setValue */
    threadSyncClass
        .Func("setValue", &ThreadSync::setValue)
        /** @squirrel ThreadSync.getValue */
        .Func("getValue", &ThreadSync::getValue);

    /** @squirrel ServerSync */
    /** @squirrel ServerSync() */
    root.Bind("ServerSync",
              DerivedClass<ServerSync, ThreadSync>(vm.GetVM(), "ServerSync")
                  /** @squirrel ServerSync.beginAuth */
                  .Func("beginAuth", &ServerSync::beginAuth)
                  /** @squirrel ServerSync.endAuth */
                  .Func("endAuth", &ServerSync::endAuth)
                  /** @squirrel ServerSync.isAuthPerformed */
                  .Func("isAuthPerformed", &ServerSync::isAuthPerformed)
                  /** @squirrel ServerSync.setAuthPerformed */
                  .Func("setAuthPerformed", &ServerSync::setAuthPerformed)
                  /** @squirrel ServerSync.isAuthPerformedSuccess */
                  .Func("isAuthPerformedSuccess", &ServerSync::isAuthPerformedSuccess));
}

#ifdef _MSC_VER
#ifndef IU_TESTS // to avoid vld memory leaks messages; We use just one thread in test cases
__declspec(thread)
#endif
HSQUIRRELVM threadVm;
#else
thread_local  HSQUIRRELVM threadVm;
#endif

std::unordered_map<HSQUIRRELVM, std::set<Stoppable*>> vmServices;
std::mutex vmServicesMutex;

void RegisterClasses(Sqrat::SqratVM& vm) {
   // Sqrat::DefaultVM::Set(vm.GetVM());

    RegisterNetworkClientClass(vm);
    RegisterRegularExpressionClass(vm);
    RegisterUploadClasses(vm);
    RegisterUploadTaskWrappers(vm);
    RegisterProcessClass(vm);
    RegisterSimpleXmlClass(vm);
    RegisterGumboClasses(vm);
    RegisterWebServerClass(vm);

//#if defined(IU_WTL) && !defined(IU_NOWEBBROWSER)
#ifdef _WIN32
    RegisterWebBrowserClass(vm);
    //RegisterHtmlDocumentClass(vm);
    //RegisterHtmlElementClass(vm);
#endif
}
void RegisterAPI(Sqrat::SqratVM& vm)
{
    threadVm = vm.GetVM();
    //sq_setcompilererrorhandler(vm_.GetVM(), CompilerErrorHandler);
    sq_setprintfunc(vm.GetVM(), printFunc, printFunc);
    RegisterConstants(vm);
    RegisterFunctions(vm);
    RegisterClasses(vm);
}
void CleanUp()
{
    CleanUpFunctions();
}

HSQUIRRELVM GetCurrentThreadVM()
{
    return threadVm;
}
void SetCurrentThreadVM(HSQUIRRELVM vm) {
    threadVm = vm;
}

void StopAssociatedServices(HSQUIRRELVM vm)
{
    {
        std::lock_guard<std::mutex> guard(vmServicesMutex);
        for (auto* it : vmServices[vm]) {
            it->stop();
        }
    }
}

void AddServiceToVM(HSQUIRRELVM vm, Stoppable* service)
{
    std::lock_guard<std::mutex> guard(vmServicesMutex);
    vmServices[vm].insert(service);
}

void RemoveServiceFromVM(HSQUIRRELVM vm, Stoppable* service)
{
    try
    {
        std::lock_guard<std::mutex> guard(vmServicesMutex);
        vmServices[vm].erase(service);
    } catch (std::exception& ex)
    {
        LOG(ERROR) << ex.what();
    }
}

void SetPrintCallback(Sqrat::SqratVM& vm, const PrintCallback& callback)
{
    std::lock_guard<std::mutex> guard(printCallbacksMutex);
    printCallbacks[vm.GetVM()] = callback;
}

void SetScriptName(Sqrat::SqratVM& vm, const std::string& fileName)
{
    std::lock_guard<std::mutex> lock(scriptNamesMutex);
    scriptNames[vm.GetVM()] = fileName;
}

void SetCurrentTopLevelFileName(Sqrat::SqratVM& vm, const std::string& fileName)
{
    std::lock_guard<std::mutex> lock(currentTopLevelFileNameMutex);
    currentTopLevelFileName[vm.GetVM()] = fileName;
}

std::string GetCurrentTopLevelFileName() {
    std::lock_guard<std::mutex> lock(currentTopLevelFileNameMutex);
    auto it = currentTopLevelFileName.find(GetCurrentThreadVM());
    if (it != currentTopLevelFileName.end()) {
        return it->second;
    }
    return {};
}
void ClearVmData(Sqrat::SqratVM& vm)
{
    std::lock_guard<std::mutex> lock(scriptNamesMutex);
    auto it = scriptNames.find(vm.GetVM());
    if (it != scriptNames.end())
    {
        scriptNames.erase(it);
    }

    auto it2 = currentTopLevelFileName.find(vm.GetVM());
    if (it2 != currentTopLevelFileName.end()) {
        currentTopLevelFileName.erase(it2);
    }
}

std::string GetScriptName(HSQUIRRELVM vm)
{
    std::lock_guard<std::mutex> lock(scriptNamesMutex);
    return scriptNames[vm];
}

void FlushSquirrelOutput(HSQUIRRELVM vm) {
    std::lock_guard<std::mutex> guard(squirrelOutputMutex);
    std::string& output = squirrelOutput[vm];
    std::lock_guard<std::mutex> guard2(printCallbacksMutex);

    if (!output.empty())
    {
        auto it = printCallbacks.find(vm);
        if (it != printCallbacks.end())
        {
            PrintCallback& callback = it->second;
            if (callback)
            {
                callback(output);
            }

        }
        output.clear();
    }
}

}

HSQUIRRELVM GetCurrentThreadHVM()
{
    return ScriptAPI::GetCurrentThreadVM();
}

