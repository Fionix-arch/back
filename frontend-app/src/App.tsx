console.log("APP STARTED");
import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { Chess } from 'chess.js';
import { Chessboard } from 'react-chessboard';

const USER_API = 'http://localhost:8000';
const CHAT_API = 'http://localhost:8002';
const CHESS_API = 'http://localhost:8001/api/game';

type ChatMessage = {
  name: string;
  message: string;
  created_at: string;
};

type StartGameResponse = {
  ok: boolean;
  gameId: string;
  playerColor: 'white' | 'black';
  engineColor: 'white' | 'black';
  status: 'active';
  engineMove?: string;
  message?: string;
  error?: string;
};

type MoveResponse = {
  ok: boolean;
  gameId?: string;
  userMove?: string;
  bestMove?: string;
  status?: 'active' | 'finished' | 'user_gave_up';
  result?: string;
  error?: string;
};

type GiveUpResponse = {
  ok: boolean;
  status?: 'user_gave_up';
  result?: string;
  error?: string;
};

type UserState = {
  id: string | null;
  nickname: string;
  ready: boolean;
};

const STORAGE_USER_ID = 'userId';
const STORAGE_USER_NAME = 'userName';
const STORAGE_NEXT_CHAT_ID = 'nextChatId';

function readStoredNextChatId() {
  const raw = localStorage.getItem(STORAGE_NEXT_CHAT_ID);
  const parsed = raw ? Number(raw) : 1;
  return Number.isFinite(parsed) && parsed > 0 ? parsed : 1;
}

function persistNextChatId(value: number) {
  localStorage.setItem(STORAGE_NEXT_CHAT_ID, String(value));
}

function formatDate(value: string) {
  const date = new Date(value);
  if (Number.isNaN(date.getTime())) return value;
  return date.toLocaleString();
}

export default function App() {
  const [user, setUser] = useState<UserState>({
    id: null,
    nickname: localStorage.getItem(STORAGE_USER_NAME) || '',
    ready: false,
  });
  const [userBooting, setUserBooting] = useState(true);
  const [userError, setUserError] = useState('');
  const [nicknameInput, setNicknameInput] = useState(localStorage.getItem(STORAGE_USER_NAME) || '');

  const [messages, setMessages] = useState<ChatMessage[]>([]);
  const [chatInput, setChatInput] = useState('');
  const [chatError, setChatError] = useState('');
  const [chatInfo, setChatInfo] = useState('');
  const [loadingChat, setLoadingChat] = useState(false);
  const [sendingMessage, setSendingMessage] = useState(false);
  const nextMessageIdRef = useRef(1);
  const chatBoxRef = useRef<HTMLDivElement | null>(null);

  const chessRef = useRef(new Chess());
  const [fen, setFen] = useState(chessRef.current.fen());
  const [gameId, setGameId] = useState<string | null>(null);
  const [playerColor, setPlayerColor] = useState<'white' | 'black' | null>(null);
  const [gameStatus, setGameStatus] = useState<'idle' | 'active' | 'finished' | 'user_gave_up'>('idle');
  const [chessError, setChessError] = useState('');
  const [chessInfo, setChessInfo] = useState('');
  const [startingGame, setStartingGame] = useState(false);
  const [makingMove, setMakingMove] = useState(false);
  const [givingUp, setGivingUp] = useState(false);

  const canSendMessage = useMemo(() => {
    return Boolean(user.ready && user.id && chatInput.trim() && !sendingMessage);
  }, [user, chatInput, sendingMessage]);

  const scrollChatToBottom = useCallback(() => {
    requestAnimationFrame(() => {
      const box = chatBoxRef.current;
      if (box) box.scrollTop = box.scrollHeight;
    });
  }, []);

  const ensureUser = useCallback(async () => {
    setUserBooting(true);
    setUserError('');

    try {
      const storedId = localStorage.getItem(STORAGE_USER_ID);
      const storedName = localStorage.getItem(STORAGE_USER_NAME) || '';

      if (storedId) {
        const check = await fetch(`${USER_API}/get_users`, {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ id: storedId }),
        });

        if (check.ok) {
          setUser({ id: storedId, nickname: storedName, ready: Boolean(storedName) });
          nextMessageIdRef.current = readStoredNextChatId();
          return;
        }

        localStorage.removeItem(STORAGE_USER_ID);
        localStorage.removeItem(STORAGE_USER_NAME);
        localStorage.removeItem(STORAGE_NEXT_CHAT_ID);
      }

      const create = await fetch(`${USER_API}/add_users`, {
        method: 'POST',
      });

      if (!create.ok) {
        throw new Error(`Не удалось создать пользователя (${create.status})`);
      }

      const created = await create.json();
      const newId = String(created.id);
      localStorage.setItem(STORAGE_USER_ID, newId);
      nextMessageIdRef.current = 1;
      persistNextChatId(1);
      setUser({ id: newId, nickname: '', ready: false });
      setNicknameInput('');
    } catch (error) {
      console.error(error);
      setUserError('Не удалось инициализировать пользователя');
    } finally {
      setUserBooting(false);
    }
  }, []);

  useEffect(() => {
    ensureUser();
  }, [ensureUser]);

  const saveNickname = useCallback(async () => {
    const name = nicknameInput.trim();
    if (!user.id || !name) return;

    setUserError('');
    try {
      const res = await fetch(`${USER_API}/add_users/add_name`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ id: user.id, name }),
      });

      if (!res.ok) {
        throw new Error(`Не удалось сохранить имя (${res.status})`);
      }

      localStorage.setItem(STORAGE_USER_NAME, name);
      setUser({ id: user.id, nickname: name, ready: true });
    } catch (error) {
      console.error(error);
      setUserError('Не удалось сохранить ник');
    }
  }, [nicknameInput, user.id]);

  const loadNextMessages = useCallback(async (limit = 20) => {
    if (loadingChat) return;

    setLoadingChat(true);
    setChatError('');
    setChatInfo('');

    try {
      const chunk: ChatMessage[] = [];

      for (let i = 0; i < limit; i += 1) {
        const id = nextMessageIdRef.current;
        const res = await fetch(`${CHAT_API}/chat/${id}`);

        if (res.status === 404) {
          break;
        }

        if (!res.ok) {
          throw new Error(`Ошибка загрузки сообщения ${id}: ${res.status}`);
        }

        const data: ChatMessage = await res.json();
        chunk.push(data);
        nextMessageIdRef.current += 1;
      }

      persistNextChatId(nextMessageIdRef.current);

      if (chunk.length > 0) {
        setMessages((prev) => [...prev, ...chunk]);
        setChatInfo(`Загружено сообщений: ${chunk.length}`);
        scrollChatToBottom();
      } else {
        setChatInfo('Новых сообщений нет');
      }
    } catch (error) {
      console.error(error);
      setChatError('Не удалось загрузить сообщения');
    } finally {
      setLoadingChat(false);
    }
  }, [loadingChat, scrollChatToBottom]);

  const resetChat = useCallback(() => {
    setMessages([]);
    nextMessageIdRef.current = 1;
    persistNextChatId(1);
    setChatInfo('Позиция чата сброшена');
    setChatError('');
  }, []);

  const sendMessage = useCallback(async () => {
    const text = chatInput.trim();
    if (!text || !user.id || !user.ready) return;

    setSendingMessage(true);
    setChatError('');
    setChatInfo('');

    try {
      const res = await fetch(`${CHAT_API}/chat`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ id: Number(user.id), message: text }),
      });

      if (!res.ok) {
        throw new Error(`Не удалось отправить сообщение (${res.status})`);
      }

      setChatInput('');
      await loadNextMessages(20);
    } catch (error) {
      console.error(error);
      setChatError('Не удалось отправить сообщение');
    } finally {
      setSendingMessage(false);
    }
  }, [chatInput, user.id, user.ready, loadNextMessages]);

  const hardResetBoard = useCallback(() => {
    chessRef.current = new Chess();
    setFen(chessRef.current.fen());
  }, []);

  const startGame = useCallback(async (color: 'white' | 'black') => {
    setStartingGame(true);
    setChessError('');
    setChessInfo('');

    try {
      hardResetBoard();

      const res = await fetch(`${CHESS_API}/start`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ playerColor: color, moveTimeMs: 300 }),
      });

      const data: StartGameResponse = await res.json();

      if (!res.ok || !data.ok) {
        throw new Error(data.error || `Не удалось начать игру (${res.status})`);
      }

      setGameId(data.gameId);
      setPlayerColor(color);
      setGameStatus('active');
      setChessInfo('Партия началась');

      if (data.engineMove) {
        chessRef.current.move(data.engineMove);
        setFen(chessRef.current.fen());
      }
    } catch (error) {
      console.error(error);
      setChessError('Не удалось начать партию');
      setGameId(null);
      setPlayerColor(null);
      setGameStatus('idle');
      hardResetBoard();
    } finally {
      setStartingGame(false);
    }
  }, [hardResetBoard]);

  const onDrop = useCallback(async (sourceSquare: string, targetSquare: string, piece: string) => {
    if (!gameId || gameStatus !== 'active' || makingMove) return false;

    const chess = chessRef.current;
    const isPromotion =
      (piece[1] === 'P' && sourceSquare[1] === '7' && targetSquare[1] === '8') ||
      (piece[1] === 'P' && sourceSquare[1] === '2' && targetSquare[1] === '1');

    const tentativeMove = chess.move(
      isPromotion
        ? { from: sourceSquare, to: targetSquare, promotion: 'q' }
        : { from: sourceSquare, to: targetSquare }
    );

    if (!tentativeMove) return false;

    const uciMove = `${sourceSquare}${targetSquare}${isPromotion ? 'q' : ''}`;
    setFen(chess.fen());
    setMakingMove(true);
    setChessError('');
    setChessInfo('');

    try {
      const res = await fetch(`${CHESS_API}/move`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ gameId, move: uciMove, moveTimeMs: 300 }),
      });

      const data: MoveResponse = await res.json();

      if (!res.ok || !data.ok) {
        chess.undo();
        setFen(chess.fen());
        throw new Error(data.error || `Ошибка хода (${res.status})`);
      }

      if (data.bestMove) {
        chess.move(data.bestMove);
        setFen(chess.fen());
      }

      if (data.status === 'finished' || data.result === 'no_legal_moves_for_engine' || chess.isGameOver()) {
        setGameStatus('finished');
        setChessInfo('Партия завершена');
      }

      return true;
    } catch (error) {
      console.error(error);
      setChessError('Не удалось отправить ход');
      return false;
    } finally {
      setMakingMove(false);
    }
  }, [gameId, gameStatus, makingMove]);

  const giveUp = useCallback(async () => {
    if (!gameId || givingUp) return;

    setGivingUp(true);
    setChessError('');

    try {
      const res = await fetch(`${CHESS_API}/give-up`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ gameId }),
      });

      const data: GiveUpResponse = await res.json();

      if (!res.ok || !data.ok) {
        throw new Error(data.error || `Не удалось сдаться (${res.status})`);
      }

      setGameStatus('user_gave_up');
      setChessInfo('Вы сдались');
    } catch (error) {
      console.error(error);
      setChessError('Не удалось завершить партию');
    } finally {
      setGivingUp(false);
    }
  }, [gameId, givingUp]);

  const resetGameUi = useCallback(() => {
    setGameId(null);
    setPlayerColor(null);
    setGameStatus('idle');
    setChessError('');
    setChessInfo('');
    hardResetBoard();
  }, [hardResetBoard]);

  return (
    <div className="min-h-screen bg-neutral-950 text-neutral-100">
      <div className="mx-auto max-w-7xl p-4 md:p-6">
        <header className="mb-6 rounded-3xl border border-neutral-800 bg-neutral-900 p-5 shadow-sm">
          <h1 className="text-2xl font-semibold">Portfolio / chat / chess</h1>
          <p className="mt-2 text-sm text-neutral-400">
            Фронтенд под текущий контракт бэкенда: user-service на 8000, chat-service на 8002 и chess-service на 8001.
          </p>
        </header>

        <div className="grid gap-6 lg:grid-cols-[360px_minmax(0,1fr)]">
          <aside className="space-y-6">
            <section className="rounded-3xl border border-neutral-800 bg-neutral-900 p-5">
              <h2 className="text-lg font-medium">Профиль</h2>

              <div className="mt-4 rounded-2xl border border-dashed border-neutral-700 p-4 text-sm text-neutral-400">
                Здесь можно поставить фото, ссылки и описание.
              </div>

              <div className="mt-4 space-y-3">
                <div className="text-sm text-neutral-400">User ID: {user.id ?? '—'}</div>
                <div className="text-sm text-neutral-400">
                  Статус: {userBooting ? 'инициализация...' : user.ready ? 'готов' : 'нужен ник'}
                </div>
              </div>

              <div className="mt-4 flex gap-2">
                <input
                  value={nicknameInput}
                  onChange={(e) => setNicknameInput(e.target.value)}
                  onKeyDown={(e) => e.key === 'Enter' && saveNickname()}
                  placeholder="Ваш ник"
                  disabled={userBooting || !user.id}
                  className="flex-1 rounded-2xl border border-neutral-700 bg-neutral-950 px-4 py-3 outline-none transition focus:border-neutral-500"
                />
                <button
                  onClick={saveNickname}
                  disabled={userBooting || !user.id || !nicknameInput.trim()}
                  className="rounded-2xl border border-neutral-700 px-4 py-3 transition hover:bg-neutral-800 disabled:cursor-not-allowed disabled:opacity-50"
                >
                  Сохранить
                </button>
              </div>

              {user.nickname && (
                <div className="mt-3 text-sm text-emerald-400">Текущий ник: {user.nickname}</div>
              )}
              {userError && <div className="mt-3 text-sm text-red-400">{userError}</div>}
            </section>

            <section className="rounded-3xl border border-neutral-800 bg-neutral-900 p-5">
              <div className="flex items-center justify-between gap-3">
                <h2 className="text-lg font-medium">Чат</h2>
                <div className="flex gap-2">
                  <button
                    onClick={() => loadNextMessages(20)}
                    disabled={loadingChat}
                    className="rounded-2xl border border-neutral-700 px-3 py-2 text-sm transition hover:bg-neutral-800 disabled:opacity-50"
                  >
                    {loadingChat ? 'Загрузка...' : 'Загрузить'}
                  </button>
                  <button
                    onClick={resetChat}
                    className="rounded-2xl border border-neutral-700 px-3 py-2 text-sm transition hover:bg-neutral-800"
                  >
                    Сброс
                  </button>
                </div>
              </div>

              <p className="mt-2 text-xs text-neutral-500">
                Этот бэкенд умеет отдавать только сообщение по точному id, поэтому чат загружается порциями вручную, без бесконечного polling.
              </p>

              <div
                ref={chatBoxRef}
                className="mt-4 h-80 overflow-y-auto rounded-2xl border border-neutral-800 bg-neutral-950 p-3"
              >
                {messages.length === 0 ? (
                  <div className="text-sm text-neutral-500">Сообщений пока нет.</div>
                ) : (
                  <div className="space-y-3">
                    {messages.map((msg, idx) => (
                      <div key={`${msg.created_at}-${idx}`} className="rounded-2xl bg-neutral-900 p-3">
                        <div className="flex items-center justify-between gap-2">
                          <span className="font-medium text-sky-300">{msg.name || 'Без имени'}</span>
                          <span className="text-xs text-neutral-500">{formatDate(msg.created_at)}</span>
                        </div>
                        <p className="mt-2 break-words text-sm text-neutral-200">{msg.message}</p>
                      </div>
                    ))}
                  </div>
                )}
              </div>

              {chatInfo && <div className="mt-3 text-sm text-emerald-400">{chatInfo}</div>}
              {chatError && <div className="mt-3 text-sm text-red-400">{chatError}</div>}

              <div className="mt-4 flex gap-2">
                <input
                  value={chatInput}
                  onChange={(e) => setChatInput(e.target.value)}
                  onKeyDown={(e) => e.key === 'Enter' && sendMessage()}
                  placeholder={user.ready ? 'Написать сообщение' : 'Сначала сохраните ник'}
                  disabled={!user.ready || sendingMessage}
                  className="flex-1 rounded-2xl border border-neutral-700 bg-neutral-950 px-4 py-3 outline-none transition focus:border-neutral-500"
                />
                <button
                  onClick={sendMessage}
                  disabled={!canSendMessage}
                  className="rounded-2xl border border-neutral-700 px-4 py-3 transition hover:bg-neutral-800 disabled:cursor-not-allowed disabled:opacity-50"
                >
                  {sendingMessage ? '...' : 'Отправить'}
                </button>
              </div>
            </section>
          </aside>

          <main className="rounded-3xl border border-neutral-800 bg-neutral-900 p-5">
            <div className="flex flex-col gap-4 md:flex-row md:items-start md:justify-between">
              <div>
                <h2 className="text-lg font-medium">Шахматы против движка</h2>
                <p className="mt-2 text-sm text-neutral-400">
                  Поддержаны start, move и give-up. Состояние партии хранится на chess-backend в памяти процесса.
                </p>
              </div>

              <div className="flex flex-wrap gap-2">
                <button
                  onClick={() => startGame('white')}
                  disabled={startingGame || gameStatus === 'active'}
                  className="rounded-2xl border border-neutral-700 px-4 py-3 transition hover:bg-neutral-800 disabled:cursor-not-allowed disabled:opacity-50"
                >
                  Белыми
                </button>
                <button
                  onClick={() => startGame('black')}
                  disabled={startingGame || gameStatus === 'active'}
                  className="rounded-2xl border border-neutral-700 px-4 py-3 transition hover:bg-neutral-800 disabled:cursor-not-allowed disabled:opacity-50"
                >
                  Чёрными
                </button>
                <button
                  onClick={resetGameUi}
                  className="rounded-2xl border border-neutral-700 px-4 py-3 transition hover:bg-neutral-800"
                >
                  Сбросить UI
                </button>
              </div>
            </div>

            <div className="mt-4 grid gap-5 xl:grid-cols-[minmax(320px,620px)_280px]">
              <div className="rounded-3xl border border-neutral-800 bg-neutral-950 p-3">
                <Chessboard
                  id="portfolio-chessboard"
                  position={fen}
                  onPieceDrop={onDrop}
                  boardOrientation={playerColor === 'black' ? 'black' : 'white'}
                  arePiecesDraggable={gameStatus === 'active' && !makingMove}
                  customBoardStyle={{ borderRadius: '16px', overflow: 'hidden' }}
                />
              </div>

              <div className="space-y-4 rounded-3xl border border-neutral-800 bg-neutral-950 p-4">
                <div>
                  <div className="text-sm text-neutral-500">Game ID</div>
                  <div className="mt-1 break-all text-sm">{gameId ?? '—'}</div>
                </div>
                <div>
                  <div className="text-sm text-neutral-500">Цвет игрока</div>
                  <div className="mt-1 text-sm">{playerColor ?? '—'}</div>
                </div>
                <div>
                  <div className="text-sm text-neutral-500">Статус</div>
                  <div className="mt-1 text-sm">{gameStatus}</div>
                </div>

                <button
                  onClick={giveUp}
                  disabled={!gameId || gameStatus !== 'active' || givingUp}
                  className="w-full rounded-2xl border border-red-800 px-4 py-3 text-red-300 transition hover:bg-red-950/40 disabled:cursor-not-allowed disabled:opacity-50"
                >
                  {givingUp ? '...' : 'Сдаться'}
                </button>

                {chessInfo && <div className="text-sm text-emerald-400">{chessInfo}</div>}
                {chessError && <div className="text-sm text-red-400">{chessError}</div>}
              </div>
            </div>
          </main>
        </div>
      </div>
    </div>
  );
}

