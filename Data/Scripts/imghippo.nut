function UploadFile(fileName, options) {
    local key = ServerParams.getParam("apiKey");
    if (key == "") {
        WriteLog("error", "[imghippo.com] API key not set!");
        return ResultCode.Failure;
    }

    local name = options.getTask().getFileTask().getDisplayName();
    nm.setUrl("https://api.imghippo.com/v1/images");
    nm.addQueryHeader("Authorization", "Bearer " + key);
    nm.addPostFieldFile("file", fileName, name, GetFileMimeType(fileName));
    local uploaded = nm.doUploadMultipartData();
    local code = nm.responseCode();
    local response = ParseJSON(nm.responseBody());

    local result = null;
    if (typeof response == "table" && "data" in response && typeof response.data == "array" && response.data.len() > 0) {
        result = response.data[0];
    }
    if (!uploaded || code < 200 || code >= 300 || typeof result != "table" ||
        !("status" in result) || result.status != "success") {
        local message = "[imghippo.com] Upload failed (HTTP " + code + ")";
        local failure = typeof result == "table" ? result : response;
        if (typeof failure == "table" && "error" in failure && typeof failure.error == "table" &&
            "message" in failure.error && typeof failure.error.message == "string") {
            message += ": " + failure.error.message;
        }
        WriteLog("error", message);
        return ResultCode.Failure;
    }

    if (!("image" in result) || typeof result.image != "table" ||
        !("url" in result.image) || typeof result.image.url != "string" || result.image.url == "") {
        WriteLog("error", "[imghippo.com] Missing image URL in upload response");
        return ResultCode.Failure;
    }

    local image = result.image;
    options.setDirectUrl(image.url);
    if ("view_url" in image && typeof image.view_url == "string" && image.view_url != "") {
        options.setViewUrl(image.view_url);
    }
    if ("thumbnail_url" in image && typeof image.thumbnail_url == "string" && image.thumbnail_url != "") {
        options.setThumbUrl(image.thumbnail_url);
    }
    return ResultCode.Success;
}

function GetServerParamList() {
	return {
		apiKey = { title = "API key", required = true }
	}
}
