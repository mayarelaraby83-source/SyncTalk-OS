# تقرير اختبار SyncTalk Final

اتختبر Build من السورس على Windows x64 26H2 باستخدام MSYS2 MINGW64 وQt 6.12.1 وGCC 16.2، وعلى Ubuntu 24.04.5 LTS amd64 داخل VM باستخدام Qt 6.4.2 وG++ 13.3. الاتنين بـRelease build.

| الاختبار | اللي اتحقق | Windows | Ubuntu |
| --- | --- | --- | --- |
| `tcp_integration` | 3 عملاء TCP فعليين، رسالة UTF-8 متقسّمة على قراءات، burst من 40 frame وتحقق من الترتيب والتطابق عند أكتر من مستقبل، roster، خروج عميل، port مشغول وإعادة تشغيل السيرفر. | Pass | Pass |
| `local_integration` | عمليتين، 80 رسالة في اتجاه و40 في الاتجاه التاني، امتلاء 16 خانة، FIFO وwraparound، منع Host مكرر، attach قبل إنشاء الجلسة وإعادة فتحها. اتأكدنا من auto-reset event على Windows ومن queue readiness على Ubuntu. | Pass | Pass |
| `gui_integration` | Qt Host وJoin في الوضعين، رسائل عربي وإنجليزي بالاتجاهين، عداد UTF-8 ورفض المسافات وحد الطول، Active Users وMonitor، إلغاء الفصل وتأكيده، تبديل الوضع مرتين، Home وإعادة الاتصال، IPv4 غلط. | Pass | Pass |
| `local_gui_process` | عمليتي Qt مستقلتين. التحقق من حالة Waiting for peer، شات بالاتجاهين، فصل طبيعي ثم قتل عملية الضيف واكتشافه وإعادة فتح الغرفة. | Pass | Pass |
| `posix_mqueue_demo` | `fork` وPOSIX mqueue وShared Memory وSemaphores مع مقارنة 40 رسالة. | خاص بـLinux | Pass |

حصيلة CTest هي **4/4 على Windows** و**5/5 على Ubuntu**. تجربة الشبكة استخدمت loopback داخل كل نظام. اختبار LAN على جهازين ماديين منفصلين وقياس استهلاك CPU أو الذاكرة لفترة طويلة خارج نطاق التحقق العملي. اختبارات القطع بتتحقق من رسائل الحالة وإعادة فتح الجلسة. البروتوكول بيضمن ترتيب stream السليم ويقدر يفقد الرسائل اللي لسه في الطريق عند انقطاع مفاجئ.

اختبار ضغط إضافي على السيرفر التنفيذي المرفق لـWindows بعث 640 رسالة على 8 دفعات. استقبل عميلين كل الـ640 رسالة بالترتيب مرة واحدة لكل رسالة.

## تشغيل الواجهة

- Ubuntu فتح بنافذة Qt xcb على شاشة افتراضية Xvfb، بالإضافة لاختبارات الواجهة offscreen.
- نسخة Windows الجاهزة فتحت نافذة Qt باستخدام ملفات DLL المرفقة وPATH خاص بمجلدات النظام فقط. نافذة التطبيق اتقفلت بنجاح، والسيرفر التنفيذي المستقل بدأ ووقف بصورة طبيعية. سكريبت البناء اتجرب بخيار `-Test -BuildOnly` من نسخة سورس مستقلة.
- الاختبارين الخاصين بالـGUI على Windows نجحوا كمان عند 780×560 مع إرسال الرسائل بـEnter. [Monitor في النافذة الصغيرة](screenshots-previous-release/monitor-compact.png)
- عينة خمول مدتها 4 ثوانٍ على شاشة الترحيب في نسخة Windows ما سجلتش زيادة في وقت CPU بدقة القياس المتاحة.
- لقطات النسخة الفعلية على Windows. [Welcome](screenshots-previous-release/welcome.png) · [Mode](screenshots-previous-release/mode.png) · [Chat](screenshots-previous-release/chat.png) · [Monitor](screenshots-previous-release/monitor.png)

## رسالة SDL3 السابقة

المصدر كان حزمة QEMU المؤقتة المستخدمة لاختبار Ubuntu على Windows. إضافة `SDL3.dll` بجانب QEMU حلّت تحميل `sdl2-compat`. تم تشغيل دورة اختبار Ubuntu التالية بنفس الأداة بعد التصحيح. SyncTalk بيعتمد على Qt في العرض، وملفات QEMU وSDL خارج حزمة المشروع. [تفاصيل طبقة التحميل من SDL](https://discourse.libsdl.org/t/sdl2-compat-init-dont-call-into-sdl3-at-all-during-dllinit/57620)
