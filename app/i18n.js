/* UI strings. Add a language by adding a table with every key of `en`
 * (missing keys fall back to English) and, for the launcher title,
 * resources/<lang>/appinfo.json. {0} is replaced by the first argument. */
(function (global) {
  'use strict';
  var STRINGS = {
    en: {
      appTitle: 'USB Audio Output',
      title: 'Sound output',
      tvName: 'TV speaker', tvDesc: 'USB off',
      usbName: 'USB audio', usbDesc: 'TV speaker off',
      bothName: 'TV + USB', bothDesc: 'Play on both',
      hint: '▲▼ Select · OK Apply · Back Close',
      checking: 'Checking status…',
      running: 'Playing on USB', starting: 'Starting USB', restarting: 'USB restart pending',
      waiting_dac: 'Waiting for USB audio device', stopped: 'USB off',
      tvOnly: 'Playing on TV speaker', noDac: 'No USB audio device',
      muted: 'TV muted', volume: 'TV volume {0}', fixed: 'fixed', usbMax: 'USB max {0}%',
      fallback: 'Disconnected: TV speaker until it is reconnected',
      applying: 'Applying…', applyFailed: 'Could not apply: {0}',
      noService: 'Cannot reach the Homebrew Channel root service.\n{0}',
      badReply: 'Unexpected controller reply: {0}',
      notConnected: 'Not connected', needDevice: 'Connect a USB audio device first.',
      unsupported: 'This TV\'s audio capture interface is not supported.',
      timeout: 'No response.',
      noBridge: 'PalmServiceBridge is unavailable'
    },
    ko: {
      appTitle: 'USB 오디오 출력',
      title: '사운드 출력',
      tvName: 'TV 스피커', tvDesc: 'USB 끔',
      usbName: 'USB 오디오', usbDesc: 'TV 스피커 끔',
      bothName: 'TV + USB', bothDesc: '둘 다 재생',
      hint: '▲▼ 선택 · OK 적용 · 뒤로 닫기',
      checking: '상태 확인 중…',
      running: 'USB 재생 중', starting: 'USB 시작 중', restarting: 'USB 재시작 대기',
      waiting_dac: 'USB 오디오 장치 연결 대기', stopped: 'USB 꺼짐',
      tvOnly: 'TV 스피커로 재생 중', noDac: 'USB 오디오 장치 없음',
      muted: 'TV 음소거', volume: 'TV 볼륨 {0}', fixed: '고정', usbMax: 'USB 최대 {0}%',
      fallback: '연결 해제됨: 다시 연결될 때까지 TV 스피커로 재생',
      applying: '적용 중…', applyFailed: '적용 실패: {0}',
      noService: '루트 서비스(Homebrew Channel)에 연결할 수 없습니다.\n{0}',
      badReply: '제어 스크립트 응답 오류: {0}',
      notConnected: '연결 안 됨', needDevice: '먼저 USB 오디오 장치를 연결하세요.',
      unsupported: '이 TV의 오디오 캡처 방식은 지원되지 않습니다.',
      timeout: '응답이 없습니다.',
      noBridge: 'PalmServiceBridge를 사용할 수 없습니다'
    },
    ja: {
      appTitle: 'USB オーディオ出力',
      title: 'サウンド出力',
      tvName: 'テレビスピーカー', tvDesc: 'USB オフ',
      usbName: 'USB オーディオ', usbDesc: 'テレビスピーカー オフ',
      bothName: 'テレビ + USB', bothDesc: '両方で再生',
      hint: '▲▼ 選択 · 決定 適用 · 戻る 閉じる',
      checking: '状態を確認中…',
      running: 'USB で再生中', starting: 'USB を起動中', restarting: 'USB 再起動待ち',
      waiting_dac: 'USB オーディオ機器の接続待ち', stopped: 'USB オフ',
      tvOnly: 'テレビスピーカーで再生中', noDac: 'USB オーディオ機器なし',
      muted: 'テレビ消音', volume: 'テレビ音量 {0}', fixed: '固定', usbMax: 'USB 最大 {0}%',
      fallback: '切断中: 再接続までテレビスピーカーで再生',
      applying: '適用中…', applyFailed: '適用できませんでした: {0}',
      noService: 'ルートサービス (Homebrew Channel) に接続できません。\n{0}',
      badReply: '制御スクリプトの応答が不正です: {0}',
      notConnected: '未接続', needDevice: '先に USB オーディオ機器を接続してください。',
      unsupported: 'このテレビの音声キャプチャー方式には対応していません。',
      timeout: '応答がありません。',
      noBridge: 'PalmServiceBridge を利用できません'
    },
    'zh-Hans': {
      appTitle: 'USB 音频输出',
      title: '声音输出',
      tvName: '电视扬声器', tvDesc: 'USB 关闭',
      usbName: 'USB 音频', usbDesc: '电视扬声器关闭',
      bothName: '电视 + USB', bothDesc: '同时播放',
      hint: '▲▼ 选择 · OK 应用 · 返回 关闭',
      checking: '正在检查状态…',
      running: 'USB 播放中', starting: 'USB 启动中', restarting: 'USB 等待重启',
      waiting_dac: '等待连接 USB 音频设备', stopped: 'USB 已关闭',
      tvOnly: '正在通过电视扬声器播放', noDac: '无 USB 音频设备',
      muted: '电视已静音', volume: '电视音量 {0}', fixed: '固定', usbMax: 'USB 最大 {0}%',
      fallback: '已断开：重新连接前使用电视扬声器',
      applying: '正在应用…', applyFailed: '应用失败：{0}',
      noService: '无法连接 root 服务（Homebrew Channel）。\n{0}',
      badReply: '控制脚本响应异常：{0}',
      notConnected: '未连接', needDevice: '请先连接 USB 音频设备。',
      unsupported: '不支持此电视的音频采集方式。',
      timeout: '没有响应。',
      noBridge: 'PalmServiceBridge 不可用'
    },
    'zh-Hant': {
      appTitle: 'USB 音訊輸出',
      title: '聲音輸出',
      tvName: '電視喇叭', tvDesc: 'USB 關閉',
      usbName: 'USB 音訊', usbDesc: '電視喇叭關閉',
      bothName: '電視 + USB', bothDesc: '同時播放',
      hint: '▲▼ 選擇 · OK 套用 · 返回 關閉',
      checking: '正在檢查狀態…',
      running: 'USB 播放中', starting: 'USB 啟動中', restarting: 'USB 等待重新啟動',
      waiting_dac: '等待連接 USB 音訊裝置', stopped: 'USB 已關閉',
      tvOnly: '正在透過電視喇叭播放', noDac: '沒有 USB 音訊裝置',
      muted: '電視已靜音', volume: '電視音量 {0}', fixed: '固定', usbMax: 'USB 最大 {0}%',
      fallback: '已中斷：重新連接前改用電視喇叭',
      applying: '正在套用…', applyFailed: '套用失敗：{0}',
      noService: '無法連線 root 服務（Homebrew Channel）。\n{0}',
      badReply: '控制指令碼回應異常：{0}',
      notConnected: '未連接', needDevice: '請先連接 USB 音訊裝置。',
      unsupported: '不支援此電視的音訊擷取方式。',
      timeout: '沒有回應。',
      noBridge: 'PalmServiceBridge 無法使用'
    },
    es: {
      appTitle: 'Salida de audio USB',
      title: 'Salida de sonido',
      tvName: 'Altavoz del TV', tvDesc: 'USB apagado',
      usbName: 'Audio USB', usbDesc: 'Altavoz del TV apagado',
      bothName: 'TV + USB', bothDesc: 'Ambos',
      hint: '▲▼ Elegir · OK Aplicar · Atrás Cerrar',
      checking: 'Comprobando estado…',
      running: 'Reproduciendo por USB', starting: 'Iniciando USB', restarting: 'USB: reinicio pendiente',
      waiting_dac: 'Esperando un dispositivo de audio USB', stopped: 'USB apagado',
      tvOnly: 'Reproduciendo por el altavoz del TV', noDac: 'Sin dispositivo de audio USB',
      muted: 'TV silenciado', volume: 'Volumen del TV {0}', fixed: 'fijo', usbMax: 'USB máx. {0} %',
      fallback: 'Desconectado: altavoz del TV hasta que se reconecte',
      applying: 'Aplicando…', applyFailed: 'No se pudo aplicar: {0}',
      noService: 'No se puede conectar con el servicio root (Homebrew Channel).\n{0}',
      badReply: 'Respuesta inesperada del script de control: {0}',
      notConnected: 'No conectado', needDevice: 'Conecta primero un dispositivo de audio USB.',
      unsupported: 'La captura de audio de este TV no es compatible.',
      timeout: 'Sin respuesta.',
      noBridge: 'PalmServiceBridge no está disponible'
    },
    fr: {
      appTitle: 'Sortie audio USB',
      title: 'Sortie audio',
      tvName: 'Haut-parleur TV', tvDesc: 'USB désactivé',
      usbName: 'Audio USB', usbDesc: 'Haut-parleur TV coupé',
      bothName: 'TV + USB', bothDesc: 'Les deux',
      hint: '▲▼ Choisir · OK Appliquer · Retour Fermer',
      checking: 'Vérification de l’état…',
      running: 'Lecture sur USB', starting: 'Démarrage de l’USB', restarting: 'USB : redémarrage en attente',
      waiting_dac: 'En attente d’un périphérique audio USB', stopped: 'USB désactivé',
      tvOnly: 'Lecture sur le haut-parleur TV', noDac: 'Aucun périphérique audio USB',
      muted: 'TV en sourdine', volume: 'Volume TV {0}', fixed: 'fixe', usbMax: 'USB max {0} %',
      fallback: 'Déconnecté : haut-parleur TV jusqu’à la reconnexion',
      applying: 'Application…', applyFailed: 'Échec de l’application : {0}',
      noService: 'Impossible de joindre le service root (Homebrew Channel).\n{0}',
      badReply: 'Réponse inattendue du script de contrôle : {0}',
      notConnected: 'Non connecté', needDevice: 'Branchez d’abord un périphérique audio USB.',
      unsupported: 'La capture audio de ce téléviseur n’est pas prise en charge.',
      timeout: 'Pas de réponse.',
      noBridge: 'PalmServiceBridge est indisponible'
    },
    de: {
      appTitle: 'USB-Audioausgabe',
      title: 'Tonausgabe',
      tvName: 'TV-Lautsprecher', tvDesc: 'USB aus',
      usbName: 'USB-Audio', usbDesc: 'TV-Lautsprecher aus',
      bothName: 'TV + USB', bothDesc: 'Beide',
      hint: '▲▼ Auswählen · OK Übernehmen · Zurück Schließen',
      checking: 'Status wird geprüft…',
      running: 'Wiedergabe über USB', starting: 'USB wird gestartet', restarting: 'USB: Neustart ausstehend',
      waiting_dac: 'Warte auf USB-Audiogerät', stopped: 'USB aus',
      tvOnly: 'Wiedergabe über TV-Lautsprecher', noDac: 'Kein USB-Audiogerät',
      muted: 'TV stumm', volume: 'TV-Lautstärke {0}', fixed: 'fest', usbMax: 'USB max. {0} %',
      fallback: 'Getrennt: TV-Lautsprecher bis zur erneuten Verbindung',
      applying: 'Wird übernommen…', applyFailed: 'Übernehmen fehlgeschlagen: {0}',
      noService: 'Root-Dienst (Homebrew Channel) nicht erreichbar.\n{0}',
      badReply: 'Unerwartete Antwort des Steuerskripts: {0}',
      notConnected: 'Nicht verbunden', needDevice: 'Schließen Sie zuerst ein USB-Audiogerät an.',
      unsupported: 'Die Audioaufnahme dieses Fernsehers wird nicht unterstützt.',
      timeout: 'Keine Antwort.',
      noBridge: 'PalmServiceBridge ist nicht verfügbar'
    }
  };

  /* BCP 47 tag (ko-KR, zh-Hant-TW, zh-CN, ...) -> table key. */
  function resolve(tag) {
    var t = String(tag || '').replace(/_/g, '-').toLowerCase(), lang = t.split('-')[0];
    if (lang === 'zh')
      return /-(hant|tw|hk|mo)(-|$)/.test(t) ? 'zh-Hant' : 'zh-Hans';
    return STRINGS[lang] ? lang : 'en';
  }

  var current = 'en';
  function setLocale(tag) {
    current = resolve(tag);
    document.documentElement.lang = current;
    return current;
  }
  function t(key) {
    var s = (STRINGS[current] && STRINGS[current][key]) || STRINGS.en[key] || key;
    for (var i = 1; i < arguments.length; i++) s = s.split('{' + (i - 1) + '}').join(String(arguments[i]));
    return s;
  }
  /* Fill every element carrying data-i18n="key". */
  function apply(root) {
    var nodes = (root || document).querySelectorAll('[data-i18n]');
    for (var i = 0; i < nodes.length; i++) nodes[i].textContent = t(nodes[i].getAttribute('data-i18n'));
    document.title = t('appTitle');
  }

  global.I18N = { setLocale: setLocale, t: t, apply: apply, resolve: resolve, strings: STRINGS };
}(window));
