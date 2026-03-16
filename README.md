 # Audio search service

 C++/Qt5 implementation of audio search service with robust
 fingerprinting algorithm and CRUD-based API.

 ## Building

 Prerequisites:

 * Qt 5.14 with GCC C++17 toolchain
 
 Commands:

```
 qmake -config release
 make
```

 ## API v1
 ### Session API

 * GET /v1/version<br />
   Get version info for a service running
   Result (JSON):

   `{"HardwareVersion":"1.0.0","ProductName":"dePhonica audio search service","SoftwareVersion":"2.1.9","result":"ok"}`

 * POST /v1/session<br />
   Initialize search session
   Payload (body, JSON):

   `{"sampleType": "f32le|s16le", "storeSessionData": true/false}`

   Result (JSON):

   `{"result":"ok","token":"{UUID}"}`

 * POST /v1/session/{TOKEN}<br />
   Add audio samples to search into a session
   Payload (body, octet-stream): audio samples as binary data
   Result (JSON):

   `{"result":"ok","samplesCollected":{INTEGER},"samplesPushed":{INTEGER}`

 * GET /v1/session/{TOKEN}[?isBlocking=true]<br />
   Get an intermediate result for a search session

   Result (JSON):

   `{"averateSearchTimePerSecond":0,"maxResultDelta":0,"result":"ok","resultTracks":[],"resultVersion":1,"sessionSearchTimeMilliseconds":0,"squareAverageDelta":0}`

 * DELETE /v1/session/{TOKEN}<br />
   Close a session and release resouces

 ### Database API

 * GET /v1/database/fingerprints[?fileName={STRING}&fromTimestamp={UNIXTIME}&toTimestamp={UNIXTIME}&fromId={INTEGER}&toId={INTEGER}&md5={STRING}&page={INTEGER}&perPage={INTEGER}]<br />
   Enumerate fingerprints in database.
   Optional parameters can be applied in any combination.

   - fileName - fragment of the fingerprint file name
   - fromTimestamp/toTimestamp - select fingerprints by file modification time
   - fromId/toId - select fingerprints by ID range
   - md5 - select fingerprint by MD5 hash value
   - page - select page when pagination is switched on
   - perPage - switch on pagination with specified number of items per page<br /><br />
   
   Result (JSON):

   `{"fingerprints":[{"chunksCount":2090,"errorMessage":"ok","file":"123/00550.fgp","fileSize":32104,"index":202,"isHashed":true,"isLoaded":true,"isValid":true,"md5":"e4f6cbcf77dd84013e27afd3342f65c7","timestamp":1587084177,"version":302}]}`

 * GET /v1/database/fingerprints/{MD5}<br />
   Get a fingerprint contents as binary data.

   Result (octet-stream).

 * POST /v1/database/fingerprints?name={STRING}&md5full={STRING}<br />
   Add fingerprint to database.
   Payload (body, octet-stream): fingerprint contents as binary data
   
   
   - fileName - track name to register in database
   - md5full - source fingerprint MD5 hash value<br /><br />

   Result (JSON):

   `{"result":"ok","incomingQueueIndex":{INTEGER},"md5full":{STRING}}`<br /><br />

 * DELETE /v1/database/fingerprints[?id={INTEGER}&name={STRING}&md5={STRING}]<br />
   Remove fingerprint data from the current instance on-the-go. Removes data both from on-disk database snapshot and from the memory image.

   Request parameters can be specified in any combination. File name is a substring used to search for file names in the database. MD5 - hex string without delimiters.

   Result (JSON):

   `{"result":"ok","removeQueueIndex":{INTEGER},"md5full":{STRING}}`
