const API_BASE_URL = "https://api.file.kiwi";
const CLIENT_ID = "filekiwi-cli";

function _Base64UrlEncode(data) {
    local result = Base64Encode(data);
    result = StrReplace(result, "+", "-");
    result = StrReplace(result, "/", "_");
    return StrReplace(result, "=", "");
}

function _HasString(obj, key) {
    return typeof obj == "table" && key in obj && typeof obj[key] == "string" && obj[key] != "";
}

function _PrintError(message) {
    local response = ParseJSON(nm.responseBody());
    local details = _HasString(response, "error") ? response.error : "";
    WriteLog("error", "[file.kiwi] " + message + " HTTP status: " + nm.responseCode()
        + (details == "" ? "" : "\n" + details));
}

function _CodeChallenge(verifier) {
    // Sha256 returns hex, PKCE needs the binary digest.
    local hex = Sha256(verifier).tolower();
    local digits = "0123456789abcdef";
    local digest = "";
    for (local i = 0; i < hex.len(); i += 2) {
        local value = digits.find(hex.slice(i, i + 1)) * 16 + digits.find(hex.slice(i + 1, i + 2));
        digest += value == 0 ? "\x00" : format("%c", value);
    }
    return _Base64UrlEncode(digest);
}

function DoLogout() {
    ServerParams.setParam("token", "");
    ServerParams.setParam("refreshToken", "");
    ServerParams.setParam("expiresAt", "");
    return 1;
}

function _RequestToken(params) {
    nm.setUrl(API_BASE_URL + "/oauth/token");
    nm.addQueryHeader("Content-Type", "application/x-www-form-urlencoded");
    if (!nm.doPost("client_id=" + CLIENT_ID + "&" + params) || nm.responseCode() != 200) {
        if (nm.responseCode() == 400 || nm.responseCode() == 401) {
            DoLogout();
        }
        _PrintError("Failed to obtain an access token. Sign in again if authorization expired.");
        return 0;
    }

    local data = ParseJSON(nm.responseBody());
    if (!_HasString(data, "access_token") || !_HasString(data, "refresh_token")
        || !("expires_in" in data) || typeof data.expires_in != "integer" || data.expires_in <= 0) {
        DoLogout();
        WriteLog("error", "[file.kiwi] Invalid OAuth token response.");
        return 0;
    }
    // Refresh tokens are single-use.
    ServerParams.setParam("refreshToken", data.refresh_token);
    ServerParams.setParam("token", data.access_token);
    ServerParams.setParam("expiresAt", (time() + data.expires_in).tostring());
    return 1;
}

function IsAuthenticated() {
    return ServerParams.getParam("refreshToken") != "" ? 1 : 0;
}

function RefreshToken() {
    local expiresAt = ServerParams.getParam("expiresAt");
    if (ServerParams.getParam("token") != "" && expiresAt != "" && time() + 30 < expiresAt.tointeger()) {
        return 1;
    }
    if (!IsAuthenticated()) {
        return 0;
    }
    return _RequestToken("grant_type=refresh_token&refresh_token=" + nm.urlEncode(ServerParams.getParam("refreshToken")));
}

function Authenticate() {
    if (IsAuthenticated()) {
        return RefreshToken();
    }

    local server = WebServer();
    local port = server.bind(0);
    if (!port) {
        WriteLog("error", "[file.kiwi] Could not start the local OAuth callback server.");
        return 0;
    }
    local redirectUri = nm.urlEncode("http://127.0.0.1:" + port + "/callback");
    local verifier = _Base64UrlEncode(CryptographicRandomBytes(32));
    local state = _Base64UrlEncode(CryptographicRandomBytes(32));
    local code = "";
    server.resource("^/callback$", "GET", function(request) {
        local query = request.queryParams;
        if (!("state" in query) || query.state != state) {
            return { responseBody = "Invalid OAuth state.", stopDelay = 0 };
        }
        if (_HasString(query, "code") && !("error" in query)) {
            code = query.code;
        }
        return {
            responseBody = code != "" ? tr("oauth.success", "Success! Now you can close this page.")
                : tr("oauth.failed", "Failed to obtain a confirmation code"),
            stopDelay = 500
        };
    }, null);

    local url = "https://file.kiwi/oauth/authorize?response_type=code&client_id=" + CLIENT_ID
        + "&redirect_uri=" + redirectUri + "&scope=upload%3Awrite&state=" + state
        + "&code_challenge=" + _CodeChallenge(verifier) + "&code_challenge_method=S256";
    if (!ShellOpenUrl(url)) {
        server.stop();
        WriteLog("error", "[file.kiwi] Could not open the browser for authorization.");
        return 0;
    }
    server.start();
    if (code == "") {
        WriteLog("error", "[file.kiwi] Authorization failed. A verified file.kiwi account is required.");
        return 0;
    }
    return _RequestToken("grant_type=authorization_code&redirect_uri=" + redirectUri
        + "&code=" + nm.urlEncode(code) + "&code_verifier=" + verifier);
}

function _PadChunkNumber(number) {
    local result = number.tostring();
    while (result.len() < 5) {
        result = "0" + result;
    }
    return result;
}

function _BuildChunkOrder(count) {
    local result = [0];
    if (count > 1) {
        result.append(count - 1);
        for (local index = 1; index < count - 1; index++) {
            result.append(index);
        }
    }
    return result;
}

function _UploadChunk(pathToFile, fileSize, secretKey, fileInfo, chunkIndex) {
    local offset = chunkIndex * fileInfo.chunkSize;
    local bytesToRead = fileInfo.chunkSize;
    if (offset + bytesToRead > fileSize) {
        bytesToRead = fileSize - offset;
    }

    local plaintext = GetFileContentsEx(pathToFile, offset, bytesToRead, false);
    local encrypted = EncryptRfc8188(plaintext, secretKey);
    local uploadUrls = fileInfo.uploadUrls;
    local chunkNumber = _PadChunkNumber(chunkIndex + 1);
    local url = uploadUrls.head + uploadUrls.path + "/" + chunkNumber + "?"
        + uploadUrls.tail + "&X-Amz-Signature=" + uploadUrls.signatures[chunkIndex];

    nm.setUrl(url);
    nm.setMethod("PUT");
    foreach (name, value in uploadUrls.headers) {
        nm.addQueryHeader(name, value);
    }
    nm.addQueryHeader("Content-Type", "application/octet-stream");

    if (!nm.doUpload("", encrypted) || nm.responseCode() < 200 || nm.responseCode() >= 300) {
        _PrintError("Failed to upload chunk " + (chunkIndex + 1) + ".");
        return false;
    }
    return true;
}

function _VerifyUpload(folderId, fileId, uploadAuth) {
    local url = API_BASE_URL + "/v3/folders/" + nm.urlEncode(folderId) + "/files/"
        + nm.urlEncode(fileId) + "/upload-status?uploadAuth=" + nm.urlEncode(uploadAuth);
    if (!nm.doGet(url) || nm.responseCode() != 200) {
        _PrintError("Failed to verify the upload.");
        return false;
    }

    local response = ParseJSON(nm.responseBody());
    if (response == null || !("complete" in response) || !response.complete) {
        WriteLog("error", "[file.kiwi] The server reports that the upload is incomplete.");
        return false;
    }
    return true;
}

function UploadFile(pathToFile, options) {
    local task = options.getTask().getFileTask();
    local fileName = task.getDisplayName();
    local fileSize = GetFileSize(pathToFile);
    if (fileSize <= 0) {
        WriteLog("error", "[file.kiwi] Empty files are not supported by the API.");
        return ResultCode.Failure;
    }

    local secretKey = CryptographicRandomBytes(16);
    local secretKeyBase64 = _Base64UrlEncode(secretKey);
    local encryptedSecretKey = Base64Encode(EncryptRfc8188(secretKeyBase64, secretKey));
    local encryptedFileName = Base64Encode(EncryptRfc8188(fileName, secretKey));
    local title = ServerParams.getParam("title");
    if (title == "") {
        title = fileName;
    }
    if (title.len() > 200) {
        title = title.slice(0, 200);
    }

    local request = {
        title = title,
        mode = "send",
        encryption = {
            ske = encryptedSecretKey
        },
        files = [{
            filename = encryptedFileName,
            filesize = fileSize,
            mimetype = GetFileMimeType(pathToFile)
        }]
    };

    nm.setUrl(API_BASE_URL + "/v3/folders");
    nm.addQueryHeader("Authorization", "Bearer " + ServerParams.getParam("token"));
    nm.addQueryHeader("Content-Type", "application/json");
    if (!nm.doPost(ToJSON(request)) || nm.responseCode() != 200) {
        if (nm.responseCode() == 401) {
            ServerParams.setParam("expiresAt", "");
        }
        _PrintError("Failed to create a WebFolder.");
        return ResultCode.Failure;
    }

    local response = ParseJSON(nm.responseBody());
    if (!_HasString(response, "folderId") || !_HasString(response, "uploadAuth")
        || !("files" in response) || typeof response.files != "array" || response.files.len() != 1) {
        WriteLog("error", "[file.kiwi] Invalid folder creation response.");
        return ResultCode.Failure;
    }

    local fileInfo = response.files[0];
    if (!_HasString(fileInfo, "fileId") || !("chunkSize" in fileInfo)
        || typeof fileInfo.chunkSize != "integer" || fileInfo.chunkSize <= 0
        || !("chunks" in fileInfo) || fileInfo.chunks != 1 + (fileSize - 1) / fileInfo.chunkSize
        || !("uploadUrls" in fileInfo)) {
        WriteLog("error", "[file.kiwi] The response does not contain upload information.");
        return ResultCode.Failure;
    }

    local urls = fileInfo.uploadUrls;
    if (!_HasString(urls, "head") || !_HasString(urls, "path") || !_HasString(urls, "tail")
        || !("headers" in urls) || typeof urls.headers != "table"
        || !("signatures" in urls) || typeof urls.signatures != "array" || urls.signatures.len() != fileInfo.chunks) {
        WriteLog("error", "[file.kiwi] Invalid signed upload URLs.");
        return ResultCode.Failure;
    }

    foreach (chunkIndex in _BuildChunkOrder(fileInfo.chunks)) {
        if (!_UploadChunk(pathToFile, fileSize, secretKey, fileInfo, chunkIndex)) {
            return ResultCode.Failure;
        }
    }

    if (!_VerifyUpload(response.folderId, fileInfo.fileId, response.uploadAuth)) {
        return ResultCode.Failure;
    }

    local folderUrl = "folderUrlBase" in response
        ? response.folderUrlBase
        : ("folderUrl" in response ? response.folderUrl : "https://file.kiwi/" + response.folderId);
    options.setViewUrl(folderUrl + "#" + secretKeyBase64);
    return ResultCode.Success;
}

function GetServerParamList() {
    return {
        title = "WebFolder title"
    };
}
