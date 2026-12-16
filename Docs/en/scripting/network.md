# Network client

## NetworkClient

Use the global `nm` to configure requests and inspect the response. Check the return value of the request and its response code. See [request examples](examples.md#http-and-ftp) and the [numeric cURL constants](curl_constants.txt).

| Method | Return type | Details |
| --- | --- | --- |
| `doGet(url: string)` | `bool` | Performs a GET request. |
| `responseBody()` | `string` | Returns the latest response body. |
| `responseCode()` | `integer` | Returns the response code (for example, 200 means HTTP OK). |
| `setUrl(url: string)` | `void` | Sets the URL for the next request. |
| `doPost(data: string)` | `bool` | Performs a POST request. |
| `addQueryHeader(name: string, value: string)` | `void` |  |
| `addQueryParam(name: string, value: string)` | `void` |  |
| `addQueryParamFile(name: string, fileName: string, displayName: string, contentType: string)` | `void` |  |
| `addPostField(name: string, value: string)` | `void` | Adds a parameter to the POST request with the name and value |
| `addPostFieldFile(name: string, fileName: string, displayName: string, contentType: string)` | `void` | Adds a file parameter to the MULTIPART/DATA POST request. |
| `responseHeaderCount()` | `integer` | Returns number of headers in response. |
| `urlEncode(str: string)` | `string` | Percent-encodes text for a URL component. |
| `urlDecode(str: string)` | `string` | Decodes percent-encoded text.<br>**Since** 1.3.2 |
| `errorString()` | `string` | Returns the error text for the last request executed (for example, "HTTP 404 not found"). |
| `doUpload(fileName: string, data: string)` | `bool` | Sending a file or data directly in the body of a PUT request |
| `setMethod(str: string)` | `void` | Allows you to manually set the type of request - POST, GET, PUT ... |
| `setCurlOption(option: integer, value: string)` | `void` | Sets a string-valued libcurl option by its numeric identifier. |
| `setCurlOptionInt(option: integer, value: integer)` | `void` | Sets the numeric value for an option of the CURL object |
| `doUploadMultipartData()` | `bool` | Sends a request to the address set by the function setUrl as parameters and files encoded in the MULTIPART/FORM-DATA format. Similar to sending a form with a file from a web page. |
| `enableResponseCodeChecking(enable: bool)` | `void` | Enables HTTP error logging. |
| `setChunkSize(size: integer)` | `void` | Sets size of current chunk.<br>**Since** 1.3.0 |
| `setChunkOffset(offset: integer)` | `void` | Set the byte offset of current chunk, relative to the beginning of the full file.<br>**Since** 1.3.0 |
| `setUserAgent(userAgentStr: string)` | `void` |  |
| `responseHeaderText()` | `string` | Returns all response headers |
| `responseHeaderByName(name: string)` | `string` |  |
| `getCurlInfoString(option: integer)` | `string` | Reads string-valued information from libcurl. |
| `getCurlInfoInt(option: integer)` | `integer` | Reads integer-valued information from libcurl. |
| `getCurlInfoDouble(option: integer)` | `float` | Reads floating-point information from libcurl. |
| `getCurlResult()` | `integer` | Returns the libcurl result code for the last transfer. |
| `getCurlResultString()` | `string` | Returns the corresponding libcurl result text. |
| `setReferer(str: string)` | `void` |  |
| `setUploadAction()` | `void` | Tells application that next request will perform file upload |
