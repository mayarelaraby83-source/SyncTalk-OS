# SyncTalk بالمصري

الصفحة دي بتوثّق إصلاحات الأرشيفين الأصليين والمرحلة الأولى من الدمج. تنقّل الواجهة وحالات الاتصال وWin32 event في النسخة النهائية مشروحين في [دليل SyncTalk Final](FINAL-GUIDE.md).

## الموجود في الملفات الأصلية

أرشيف TCP فيه تطبيق بسيط للسيرفر والعميل وملفات demo. السيرفر كان بيفترض ضمنيًا إن كل أجزاء الرسالة هتوصل خلال نفس استدعاء polling. لو قرأ جزء وبعدين `recv` رجعت `EAGAIN`، البايتات اللي اتقرت كانت بتضيع. الإرسال على socket غير حاجب كان ممكن يلف بسرعة عند وجود عميل مش بيقرأ. أرشيف Connectify فيه shared memory وring buffer وPOSIX semaphores وPOSIX message queue واختبار producer/consumer. الإنشاء كان ممكن يعيد تهيئة segment قيد الاستخدام أو يفصل اسمه، والـconsumer في الاختبار كان بيخاطر بإعادة حذف pointer لو محاولة attach فشلت بعد `delete`. بعض التعليقات القديمة كانت بتشير لملفات شرح مش موجودة في الأرشيف.

## سجل التعديلات

| الملف | التعديل والسبب |
| --- | --- |
| `include/SharedMemory.h` | دمج تعريف `Message` المكرر من المشروعين. الاسم 32 بايت والنص 256 بايت شامل terminator. نفس إطار الـTCP القديم حجمه 288 بايت، ونفس شكل الـring الأصلي. اسم مصفوفة الـring بقى `entries` عشان تعريف `slots` بتاع Qt مايتعارضش معاه عند تضمين الـheader. |
| `src/TcpServer.cpp` و`include/TcpServer.h` | احتفظنا بنموذج TCP broadcast مع sockets فعلية و`select` داخل `std::thread`. لكل socket سجلّ incoming وإزاحة بتستمر بين القراءات. الإرسال FIFO جزئي بإزاحة منفصلة، والسيرفر بيرجع لـ`select` لحد ما الـsocket يبقى writable. |
| `src/TcpServer.cpp` | حد أقصى 32 socket و128 frame منتظر للعميل الواحد. خروج عميل بطيء أو مفصول ينضّف الـsocket بتاعه ويخلّي باقي الشات يكمّل. خطأ listen بيتبلّغ قبل فتح الشات. الإقفال بياخد thread join بعد ما انتظار `select` ينتهي. |
| `src/TcpServer.cpp` و`src/ChatSession.cpp` | تطبيق Qt بيعرّف اسمه برسالة تحكّم `$hello` وبيستقبل `$roster` و`$member`. الـcontrol frames بتوصل للعملاء اللي سجلوا نفسهم. عميل الـdemo القديم يقدر يبعت ويستقبل الرسائل العادية بصيغة 288 بايت. |
| `src/ChatSession.cpp` | استبدال طبقة عميل الـdemo بعميل GUI بيستخدم `QTcpSocket`. القراءة بتسيب البيانات في buffer بتاع Qt لحد ما يتوفر frame كامل. Qt بياخد باله من partial writes على الشبكة. إرسال الرسالة من الواجهة معناه إنها اتقبلت في قائمة الإرسال المحلية. |
| `src/SharedMemory.cpp` | Linux بيحتفظ بـ`shm_open` و`ftruncate` و`mmap`. الإنشاء بقى حصري بـ`O_EXCL` وصلاحيات `0600`، والـattach بيتأكد من الحجم والـmagic والـversion. مسارات الفشل بتقفل الـdescriptor وتلغي الاسم لو الإنشاء كان تم من نفس العملية. الـHost بيهيّئ كائن الـring جوّه الـmapping على النظامين. |
| `src/SemaphoreManager.cpp` | منع `sem_unlink` الاستباقي. احتفظنا بـempty/full/mutex وبتنضيف الموارد وقت الفشل؛ الانتظار صفر بقى `sem_trywait` للواجهة. |
| `src/MessageQueue.cpp` | إنشاء حصري وصلاحيات خاصة بصاحبها، فحص الحجم بالضبط، وإعادة المحاولة على `EINTR` بنفس الموعد النهائي. الـqueue بيراعي حد Linux للرسائل. |
| `src/LocalChannel.cpp` | إنشاء اتجاهين مستقلين عشان الرسالة تروح للطرف الآخر، والعمليتين يقدروا يبعتوا لبعض في نفس الوقت. لو تم حجز empty أو full وتعذّر أخذ mutex، بنرجّع الحجز قبل ما نعيد المحاولة. |
| `src/WinIpc.cpp` | تطبيق الحلقات نفسها على Windows باستخدام `CreateFileMapping` و`MapViewOfFile` و`CreateSemaphore`. Linux هو المسار اللي بيشغّل POSIX message queues، وWindows بيصحي الاستقبال بـtimer قصير. |
| `src/ChatSession.cpp` | تحكم في ملكية الـroom والـguest seat بـ`QLockFile`. الـhost بينشئ اسم session عشوائي وينشره بـ`QSaveFile` بعد ما كل موارد الـIPC تجهز. إعادة فتح الغرفة بتبدأ جيل جديد من الموارد. |
| `tests/ipc_demo.cpp` | إصلاح الـattach المتكرر بـRAII بدل الـraw pointers، وإرجاع تصريح semaphore مع فشل القفل. الاختبار بيقارن الـ40 payloads في الـqueue والـring بالترتيب المتوقع. تشغيل `fork` بياخد اسم فريد لكل تجربة. |
| `src/MainWindow.cpp` و`src/Visuals.h` و`src/ModeTile.h` و`synctalk.qss` | بناء شاشات الـGUI وإضافة illustration مرسومة بـQt وtheme متناسق بالبنفسيجي والـlavender والـnavy. |
| `CMakeLists.txt` و`.vscode/extensions.json` | نقطة build واحدة للتطبيق والسيرفر والاختبارات. CMake بيختار backend النظام تلقائيًا. |
| `tests/*integration*` و`docs/` | اختبارات قابلة للتكرار للـTCP والـIPC والواجهات. جزء Linux بيتأكد إن وصول تنبيه POSIX بيخلّي الـdescriptor قابل للقراءة وإن تفريغ التنبيهات بيسيب الرسائل جوّه الـring. اختبار العمليتين بيعتمد على حالة الـGuest عشان يقبل خروجه سواء حصل قبل أو أثناء الانتظار. |

## الـGUI بتتعمل إزاي

**Welcome**. أول عنصر في `QStackedWidget` الرئيسي هو صفحة الترحيب. فيها `QHBoxLayout` بيحط النص والكروت على الشمال، و`WelcomeArt` على اليمين. الرسم بيتعمل جوه `paintEvent` بـ`QPainter` مع scale حسب المساحة الفعلية، عشان تفاصيل اللابتوب وفقاقيع الشات تفضل بنفس النسب.

**Choose Mode → Configure → Connect**. صفحة الإعدادات فيها `QStackedWidget` أصغر وراه Steps rail. `QButtonGroup` بيخلّي اختيار Network أو Local حصري. نفس صفحة Configure بتغيّر الحقول حسب الوضع. Network محتاج عنوان وport للـJoin، والـHost بيشغّل السيرفر جوّه التطبيق. Local محتاج اسم غرفة، وHost/Join بيتربطوا بنفس اسم الغرفة. الضغط على Connect بيبني `ChatConfig` وبيبعتها لـ`ChatSession::open`. إشارة `ready` تفتح مساحة الشغل وإشارة `ended` ترجع للـConfigure وتعرض السبب. انتظار الـTCP له timeout وزر Cancel.

**Chat workspace**. الـsidebar بيربط Chats وActive Users وSystem Monitor وSettings بصفحات فرعية في `QStackedWidget`. الواجهة بتعرض General كغرفة جماعية واحدة. شاشة الرسائل فيها `QScrollArea` وصف لكل bubble. رسالة المستخدم بتظهر على اليمين، والوارد على الشمال. النص بيترسم كنص عادي، وQt بيعرض النص العربي والـUnicode من UTF-8. الإرسال بضغطة Enter أو زر Send. حد 255 بايت للرسالة و31 بايت للاسم قبل الـterminator، فعدد الحروف العربي الممكن أقل من الإنجليزي حسب عدد بايتات كل حرف. المساحة المعروضة بتحتفظ بآخر 500 رسالة في الجلسة الحالية.

**الربط بالاتصال**. الواجهة بتسلم النص لـ`ChatSession::send`، ولو نجح بتضيف الفقاعة للـlayout وبتحدّث عدّاد Sent. المستقبل بيحوّل البايتات لـ`QString` ويطلع إشارة `received` بتضيف الرسالة الواردة. Network worker مسؤول عن الـserver sockets وQt event loop مسؤول عن الـclient socket والـwidgets. في Local عمليات الـsemaphore اللي بتتعمل من واجهة Qt فورية. على Linux، POSIX queue بتبعت تنبيه والـ`QSocketNotifier` يصحي المستقبل؛ الـring هو المصدر الأساسي للبيانات، والـtimer بيستكمل الاستقبال لو الـqueue اتملى أو التنبيه اتأخر. على Windows، نفس الـtimer بيشيّك كل 25ms. كل تحديث للـwidgets بيحصل على GUI thread.

**System Monitor**. الواجهة بتسجل فرق Sent وReceived كل ثانيتين، وتحتفظ بآخر 24 عينة. `FlowChart` بيرسم خطوط وألوان واضحة بتناسب أي حجم widget. في Local بنقرأ `count` من الـring الخاص بالإرسال تحت نفس binary semaphore المستخدم في الكتابة. Empty وFull المعروضين هما المساحات الفاضية والمشغولة في الـsnapshot، وحجز semaphore لحظي بين الخطوات ممكن يغيّر القيمة الفعلية للـOS قبل تحديث الـring. في TCP الـHost بيعرض عدد sockets وframes اللي السيرفر عالجها، وJoin بيعرض عدد الأعضاء اللي سجلوا أسماءهم.

**Settings**. إعداد عرض الوقت بيتحفظ محليًا بـ`QSettings` وبيطبق على الرسائل الجديدة. Disconnect بيوقف الـtimer ويفصل الـsocket أو الـmapping ويفضّي الجلسة.

## المقصود بتزامن الـLocal IPC

لكل اتجاه فيه ring سعته 16. المنتج بياخد empty وبعده mutex، يكتب ويحرك tail ويرفع full. المستهلك بياخد full وبعده mutex، يقرا ويحرك head ويرفع empty. الانتقال من آخر slot لأول واحد بيتعمل بـmodulo السعة. الـlocks تمنع اتنين من تعديل نفس الـring في نفس اللحظة. لو عملية اتقتلت جوا الـcritical section، الـbinary semaphore ممكن يفضل محجوز في الجيل القديم؛ الواجهة بتكتشف فقد الطرف التاني وبتطلب بدء جلسة جديدة. على Linux الإغلاق الطبيعي بيمسح أسماء موارد الـPOSIX. الإيقاف القسري ممكن يسيب أسماء عشوائية قديمة لحد تنظيف النظام أو إعادة التشغيل.

## حدود النسخة

Local Chat غرفة بين Host وGuest واحد. Network Chat غرفة General واحدة. الشكل المرجعي فيه رموز مكالمات ومرفقات ومحادثات خاصة؛ وظائف الإصدار ده هي الشات النصي الجماعي في الشبكة والشات النصي بين عمليتين محليًا، مع المتابعة والإعدادات. TCP في نسخة معمل الـOS بيتبادل frames بصيغة مباشرة من غير مصادقة أو تشفير.

