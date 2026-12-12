# سجل التعديلات

## SyncTalk Final

- Windows هو المسار الأساسي للتطوير والتشغيل. سكريبت PowerShell بيبني، يختبر، ويشغّل المشروع من VS Code. مصدر Ubuntu والـPOSIX backend موجودين في نفس المشروع.
- Local Chat بقى يفرّق بين تجهيز الموارد، انتظار الطرف التاني، الاتصال، الفصل والخطأ. Windows بيستخدم named auto-reset event لتنبيه الاستقبال، والـPOSIX mqueue لسه مستخدم على Ubuntu.
- ضفنا Home وBack وSwitch Mode وDisconnect، وتأكيد الخروج، وإعادة الاتصال من نفس النافذة. كل مسار خروج بيقفل الجلسة ويمسح اشتراكات التنبيه قبل تحرير مواردها.
- ضفنا logo وأيقونات SVG، وجددنا شاشة الترحيب والـsidebar والـSettings وقائمة المستخدمين وحالة الشات قبل أول رسالة.
- زر Send بيتفعّل لما الجلسة جاهزة والنص صالح. ضفنا عداد UTF-8 وبيان سبب رفض النص الطويل. القائمة والـMonitor بيعرضوا حالة الجلسة وبيانات فعلية.
- وسعنا الاختبارات لتغطي التبديل، التراجع عن تأكيد الفصل، إدخال عنوان غلط، الـUTF-8، خروج الضيف فجأة، وإعادة فتح غرفة IPC.

## 2026-12-12 source update
- Live outgoing ring occupancy, head/tail and write count; extended IPC snapshot tests. See docs/UPDATE.md.

## Release candidate
See docs/UPDATE.md for implemented changes and outstanding verification.

## UI refresh
- Numbered incoming/outgoing ring cells, occupancy colors, head/tail outlines, KPI cards and session duration.
- Explicit submitted status, manual session transcript export, settings reset and About panel.
- Backend unchanged; Linux core tests passed 3/3. Qt GUI and Windows packaging require validation on Windows. No delivery ACK, persistent history, latency measurement or crash recovery added.
