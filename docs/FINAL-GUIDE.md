# SyncTalk Final للمناقشة

## Architecture

`MainWindow` هو الـpresentation والـnavigation. بيتعامل مع `ChatSession` من خلال `open` و`send` و`close`، وبيسمع `ready` و`stateChanged` و`rosterChanged` و`received` و`ended`. `ChatSession` بيختار بين TCP أو LocalChannel. CMake بيبني نفس واجهة Qt Widgets وQSS وSVG على Windows وUbuntu. التنفيذ اللي بيتعامل مع الـkernel بيتحدد وقت البناء.

### Network Chat

Host بيبدأ `TcpServer`، والسيرفر بيعمل bind وlisten وبيشغّل `select` في `std::thread`. الـGUI بتفتح `QTcpSocket` كعميل على localhost للـHost أو على عنوان الـJoin. كل client socket له frame جاري استقباله وoffset لإكماله، وقائمة frames جاهزة للإرسال مع offset منفصل. TCP عبارة عن byte stream، فالسيرفر يجمّع 288 بايت قبل توزيع الرسالة. الـworker بيوزع الرسائل على بقية الـsockets، والـGUI بتضيف رسالة صاحبها مرة واحدة عند قبولها في قائمة الإرسال. Qt بتستقبل بصورة asynchronous وبتسيب الواجهة ترد على المستخدم.

السيرفر مهيأ لـ32 socket، وقائمة الانتظار bounded عشان عميل بطّيء مايملاش الذاكرة أو يعطّل الباقي. في الانقطاع أو امتلاء قائمة العميل البطّيء، الجلسة المعنية بتتقفل. العدّاد Sent معناه اتقبلت للإرسال. رسائل TCP الجاري إرسالها وقت انقطاع مفاجئ ممكن ماتكونش وصلت، لأن البروتوكول مفيهوش delivery ACK أو إعادة إرسال بعد reconnect. ترتيب وعدم تكرار الرسائل داخل الاتصال السليم بيتحققوا في الاختبارات. مفيش replay تلقائي بعد reconnect.

الـroster جاي من تسجيل أسماء عملاء SyncTalk برسائل تحكم فوق نفس الـframing. العميل اللي ما سجلش اسم ممكن يتوافق مع wire format القديم. إغلاق الـHost بيفصل عميله، يطلب وقف الـworker ويعمل join ويقفل listener وclient sockets.

### Local Chat

الـHost بياخد room lock وينشئ جيل موارد باسم عشوائي. عبارة عن اتنين Shared Memory mappings، واحد لكل اتجاه. كل mapping فيه FIFO Ring Buffer سعته 16، بمؤشرات head وtail وcount. اسم الجيل بيتنشر بعد اكتمال تجهيز الـmappings والـsemaphores والتنبيهات. الـGuest بياخد guest lock وبيفتح نفس الموارد. الأقفال تمنع Host تاني أو Guest تاني لنفس الجلسة.

المنتج بياخد تصريح `empty` ثم الـbinary semaphore `mutex`، يكتب رسالة ويحدث tail، يزيد `full` ويفك `mutex`. المستهلك بياخد `full` ثم `mutex`، يقرا ويحرك head ويزيد `empty`. لو القفل مش متاح فورًا بنرجع التصريح المحجوز. لو الـring اتملى، الواجهة بتعرض رسالة Retry وتسيب النص في الـcomposer.

على Windows، `CreateFileMapping` و`MapViewOfFile` مسؤولين عن الذاكرة، و`CreateSemaphore` يعمل الـsemaphores. بعد نشر الـframe وفك القفل، المنتج يعمل `SetEvent` على Windows named auto-reset event. `QWinEventNotifier` يصحّي مسار الاستقبال. التنبيه ممكن يمثل أكتر من رسالة، عشان كده الاستقبال بيفرّغ الـring لحد عدم توفر frame. على Ubuntu، `shm_open` و`mmap` وPOSIX named semaphores بيعملوا نفس الدور، والـPOSIX message queue و`QSocketNotifier` بيعملوا التنبيه. في التنفيذين، الـring هو مصدر النص، والـtimer بيعمل retry قصير ويتابع خروج الطرف التاني. لو عملية قفلت فجأة وهي ماسكة mutex، السيرفر المحلي يقفل الجيل المصاب بعد اكتشاف غياب الطرف التاني، والـreconnect يبدأ موارد جديدة.

### Qt والـSystem Monitor

`QStackedWidget` بيدير Welcome والـwizard والـworkspace، وStack تاني لصفحات Chats وActive Users وMonitor وSettings. كل صفحة مركبة بـ`QHBoxLayout` و`QVBoxLayout` وبتكبر وتصغر مع النافذة لحد أقل عرض مدعوم. الأيقونات SVG داخل Qt Resource System، وبنرسمها بـ`QSvgRenderer`. الـQSS بيحدد الألوان والـstates والـbubbles، و`QPainter` بيرسم illustration الترحيب والـChart. Active Users بيعرض كل اسم مع Avatar بالحرف الأول وحالة واقعية. وقت الرسالة المرسلة حسب ساعة الجهاز عند الإرسال، ووقت الرسالة الواردة حسب ساعة الجهاز عند الاستقبال. Show timestamps بيتحفظ من Settings.

`textChanged` يعيد حساب `toUtf8().size()` ويفعّل زر Send لما الجلسة Connected والنص فيه حرف والحد 255 بايت. `returnPressed` وزر Send بيمروا من نفس handler. الخطأ بيتشال لما النص يتصلح. الـScroll بيتحرك للآخر مع رسالة جديدة. سجل العرض في الذاكرة محدود بآخر 500 رسالة خلال الجلسة.

Monitor بياخد sample كل ثانيتين. Sent وReceived جايين من عمليات حقيقية جوّه الجلسة، والرسم بيقارنهما بالعينة السابقة. الـHost في Network بيعرض الـworker وحالة الـsockets من atomic counters. الـJoin بيعرض socket العميل والـroster. Local بيعرض count للـoutgoing ring تحت قفله وقت snapshot. قيم Empty وFull المعروضة معناها الخانات الفاضية والممتلئة لحظة العينة، وMutex معروض كآلية حماية. القراءات ماتستناش lock، فلو مش متاح بتتجرّب في العينة التالية.

## أهم التغييرات قبل وبعد

| المشكلة | قبل | بعد |
| --- | --- | --- |
| Local بيعرض Connected قبل الطرف التاني | `connected_ = true` بمجرد تجهيز IPC | `WaitingForPeer` بعد التهيئة و`Connected` بعد hello من الطرف التاني |
| اكتشاف رسائل Local على Windows | loop بتايمر 25ms | `put → postFull → unlock → SetEvent` مع notifier وتايمر احتياطي |
| الفصل والتنقل | Disconnect في Settings فقط | أزرار عامة في workspace، وكلها بتمر على تأكيد وبعده `session_.close()` |
| نص فاضي أو أكبر من الحد | الرفض بعد محاولة الإرسال | `textChanged` يحدث عداد UTF-8 ويعطّل Send قبل المحاولة |
| تجزئة TCP في الأرشيف الأول | offset بيبدأ من صفر كل poll | `Peer::received` و`Peer::sent` مستمرين بين دورات `select` |
| تهيئة IPC في الأرشيف الأول | إنشاء ممكن يشيل اسم resource شغّال | موارد حصرية بأسماء خاصة لكل جيل وإدارة Create/Attach منفصلة |
| الـroster | قائمة نصية بسيطة | حالة الجلسة وعدد الأعضاء وAvatar لكل اسم |
| الرسم والهوية | علامات نصية بدل الأيقونات وعمود غرفة واحد فارغ غالبًا | SVG، toolbar حقيقية، وواجهة شات أوسع فيها empty state |

### أمثلة من مسار التنفيذ

قبل فصل حالة تجهيز Local IPC عن الاتصال، نهاية `openLocal` كانت بتعتبر الجلسة متصلة فورًا:

```cpp
connected_ = true;
localTimer_.start();
emit ready();
```

دلوقتي `ready` معناها إن شاشة الغرفة تقدر تظهر. حالة الاتصال بتتغيّر بعد تبادل hello:

```cpp
setState(ConnectionState::WaitingForPeer);
localTimer_.start();
emit ready();

// When the guest receives the host hello:
setState(ConnectionState::Connected);
```

في Windows كان الوصول للرسالة بيتكشف بالـtimer. دلوقتي كتابة الـframe وتصريح `full` بيسبقوا التنبيه:

```cpp
ring.memory.put(value);
ring.sems.postFull();
ring.sems.unlock();
ring.notice.signal();  // SetEvent on Windows
```

فحص الـcomposer بقى جزء من التفاعل مع الكتابة ومربوط بنفس حالة الاتصال:

```cpp
const auto bytes = text.toUtf8().size();
const bool oversized = bytes >= TEXT_SIZE;
send_->setEnabled(session_.connected() && !text.trimmed().isEmpty() && !oversized);
```

## خريطة الملفات

- `CMakeLists.txt` يكوّن `synctalk_core` و`synctalk_ui` و`SyncTalk` و`synctalk-server` والاختبارات. Ubuntu بيضيف `ipc_demo`.
- `src/main.cpp` نقطة دخول Qt وتحميل الستايل.
- `include/MainWindow.h` و`src/MainWindow.cpp` الشاشات، التنقل، إعداد الجلسة، chat bubbles، roster والـMonitor.
- `src/Icons.h` يقرأ SVG من Qt resources. `src/ModeTile.h` يرسم كروت اختيار السيستم. `src/Visuals.h` يرسم الـWelcome والـChart.
- `synctalk.qss` الألوان والخطوط وشكل الـwidgets. `assets/*.svg` اللوجو وأيقونات الـsidebar والأوامر.
- `include/ChatSession.h` و`src/ChatSession.cpp` الـstate machine والربط بين الـGUI والاتصال وإدارة دورة حياة الجلسة.
- `include/TcpServer.h` و`src/TcpServer.cpp` تشغيل السيرفر والـworker واستقبال وإرسال الـframes. `src/server_main.cpp` السيرفر المستقل للـdemo والاختبار.
- `include/SharedMemory.h` يعرّف frame ثابت وlayout الـring. `src/SharedMemory.cpp` فيه POSIX mapping والدوال المشتركة لإدارة الـring.
- `include/SemaphoreManager.h` واجهة إدارة الـsemaphores. `src/SemaphoreManager.cpp` تنفيذ Ubuntu. `src/WinIpc.cpp` تنفيذ mapping وsemaphores وevent على Windows.
- `include/MessageQueue.h` و`src/MessageQueue.cpp` إدارة POSIX message queue وعملية التنبيه على Ubuntu.
- `include/LocalChannel.h` و`src/LocalChannel.cpp` تنظيم الـring والـsemaphores والتنبيه لكل اتجاه.
- `tests/tcp_integration.py` الاختبار الشبكي بعملاء فعليين وframe fragmentation. `tests/local_integration.cpp` و`.py` يشغلوا عمليتين ويختبروا السعة والـFIFO والتنبيه وإعادة الإنشاء.
- `tests/gui_integration.cpp` اختبار شاشات Qt، الاتصال، الـUTF-8، الفصل والتبديل، وتشغيل عمليتين واختبار الخروج المفاجئ. `tests/ipc_demo.cpp` يراجع ربط POSIX mqueue والـring بين parent وchild.
- `Run-SyncTalk.ps1` البناء والتشغيل والاختبارات من Windows. `.vscode/extensions.json` الإضافات المقترحة.

## أسئلة المناقشة

**ليه استخدمنا اتنين ring buffers؟** كل اتجاه له كاتب وقارئ، فكل طرف يقدر يرسل ويستقبل من غير ما يقرا الرسالة اللي كتبها.

**إيه الفرق بين empty وfull وmutex؟** الأول والتاني counting semaphores لحجز الخانات قبل تعديل الـring. التالت binary semaphore يمنع الدخول المتزامن للجزء الحرج.

**هل event وqueue بيحملوا نفس الرسالة؟** Windows event إشارة فقط. POSIX queue ممكن تحمل payload، لكن في GUI بنستخدمها للتنبيه ونقرأ الحمولة من الـring. الـPOSIX demo بيقارن الحمولة بين الاتنين.

**ليه send وrecv على TCP بيحتاجوا offsets؟** لأن القراءة والكتابة ممكن ترجع بجزء من العدد المطلوب حتى لو الـsocket سليم.

**هل الـMonitor بيغيّر التزامن؟** بيقرأ snapshot صغيرة تحت نفس القفل باستخدام try-lock، والـTCP stats من atomics. الرسم نفسه في GUI thread.

**إيه اللي بيحصل لما أبدّل السيستم؟** نفس نافذة Qt تعرض التأكيد، تقفل الجلسة، تفصل notifier أو socket وتوقف worker، وبعدين تفتح اختيار السيستم التاني.

**ليه الحروف العربي بتقرب من الحد أسرع؟** الحرف ممكن يستهلك أكتر من بايت في UTF-8. الـprotocol بيحدد سعة بالبايت.
