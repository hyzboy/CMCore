#include"XCBWindow.h"

#include<hgl/io/event/KeyboardEvent.h>
#include<hgl/io/event/MouseEvent.h>
#include<hgl/log/Log.h>

#include<string.h>

namespace hgl
{
    namespace
    {
        bool CheckVoidCookie(xcb_connection_t *connection,xcb_void_cookie_t cookie)
        {
            xcb_generic_error_t *error=xcb_request_check(connection,cookie);

            if(!error)
                return(true);

            free(error);
            return(false);
        }

        uint32 ShiftedKeysym(uint32 keysym)
        {
            switch(keysym)
            {
                case '1': return '!';
                case '2': return '@';
                case '3': return '#';
                case '4': return '$';
                case '5': return '%';
                case '6': return '^';
                case '7': return '&';
                case '8': return '*';
                case '9': return '(';
                case '0': return ')';

                case '`': return '~';
                case '-': return '_';
                case '=': return '+';
                case '[': return '{';
                case ']': return '}';
                case '\\': return '|';
                case ';': return ':';
                case '\'': return '"';
                case ',': return '<';
                case '.': return '>';
                case '/': return '?';

                default: return keysym;
            }
        }

        uint32 ResolveKeypadKeysym(uint32 keysym,bool num_lock)
        {
            if(!num_lock)
                return(keysym);

            switch(keysym)
            {
                case 0xFF9C: return 0xFFB1; // KP_End
                case 0xFF99: return 0xFFB2; // KP_Down
                case 0xFF9B: return 0xFFB3; // KP_Next
                case 0xFF96: return 0xFFB4; // KP_Left
                case 0xFF9D: return 0xFFB5; // KP_Begin
                case 0xFF98: return 0xFFB6; // KP_Right
                case 0xFF95: return 0xFFB7; // KP_Home
                case 0xFF97: return 0xFFB8; // KP_Up
                case 0xFF9A: return 0xFFB9; // KP_Prior
                case 0xFF9E: return 0xFFB0; // KP_Insert
                default: return keysym;
            }
        }

        io::KeyboardButton KeySymToButton(uint32 keysym,uint16 state)
        {
            keysym=ResolveKeypadKeysym(keysym,(state&XCB_MOD_MASK_LOCK)!=0);

            if(keysym>='a'&&keysym<='z')
                return static_cast<io::KeyboardButton>(static_cast<uint32>(io::KeyboardButton::A)+(keysym-'a'));

            if(keysym>='A'&&keysym<='Z')
                return static_cast<io::KeyboardButton>(static_cast<uint32>(io::KeyboardButton::A)+(keysym-'A'));

            if(keysym>='0'&&keysym<='9')
                return static_cast<io::KeyboardButton>(static_cast<uint32>(io::KeyboardButton::_0)+(keysym-'0'));

            if(keysym>=0xFFBE&&keysym<=0xFFC9)
                return static_cast<io::KeyboardButton>(static_cast<uint32>(io::KeyboardButton::F1)+(keysym-0xFFBE));

            if(keysym>=0xFFB0&&keysym<=0xFFB9)
                return static_cast<io::KeyboardButton>(static_cast<uint32>(io::KeyboardButton::Num0)+(keysym-0xFFB0));

            switch(keysym)
            {
                case 0x0020: return io::KeyboardButton::Space;
                case 0x0060: return io::KeyboardButton::Grave;
                case 0x002D: return io::KeyboardButton::Minus;
                case 0x003D: return io::KeyboardButton::Equals;
                case 0x005C: return io::KeyboardButton::BackSlash;
                case 0x005B: return io::KeyboardButton::LeftBracket;
                case 0x005D: return io::KeyboardButton::RightBracket;
                case 0x003B: return io::KeyboardButton::Semicolon;
                case 0x0027: return io::KeyboardButton::Apostrophe;
                case 0x002C: return io::KeyboardButton::Comma;
                case 0x002E: return io::KeyboardButton::Period;
                case 0x002F: return io::KeyboardButton::Slash;

                case 0xFF1B: return io::KeyboardButton::Esc;
                case 0xFF08: return io::KeyboardButton::BackSpace;
                case 0xFF09:
                case 0xFE20: return io::KeyboardButton::Tab;
                case 0xFF0D: return io::KeyboardButton::Enter;
                case 0xFFE5: return io::KeyboardButton::CapsLock;

                case 0xFFE1: return io::KeyboardButton::LeftShift;
                case 0xFFE2: return io::KeyboardButton::RightShift;
                case 0xFFE3: return io::KeyboardButton::LeftCtrl;
                case 0xFFE4: return io::KeyboardButton::RightCtrl;
                case 0xFFE9: return io::KeyboardButton::LeftAlt;
                case 0xFFEA:
                case 0xFE03: return io::KeyboardButton::RightAlt;
                case 0xFFEB: return io::KeyboardButton::LeftOS;
                case 0xFFEC: return io::KeyboardButton::RightOS;
                case 0xFF67: return io::KeyboardButton::RightMenu;

                case 0xFF61: return io::KeyboardButton::PrintScreen;
                case 0xFF14: return io::KeyboardButton::ScrollLock;
                case 0xFF13:
                case 0xFF6B: return io::KeyboardButton::Pause;

                case 0xFF63: return io::KeyboardButton::Insert;
                case 0xFFFF: return io::KeyboardButton::Delete;
                case 0xFF50: return io::KeyboardButton::Home;
                case 0xFF57: return io::KeyboardButton::End;
                case 0xFF55: return io::KeyboardButton::PageUp;
                case 0xFF56: return io::KeyboardButton::PageDown;
                case 0xFF52: return io::KeyboardButton::Up;
                case 0xFF54: return io::KeyboardButton::Down;
                case 0xFF51: return io::KeyboardButton::Left;
                case 0xFF53: return io::KeyboardButton::Right;

                case 0xFF7F: return io::KeyboardButton::NumLock;
                case 0xFFAB: return io::KeyboardButton::NumAdd;
                case 0xFFAD: return io::KeyboardButton::NumSubtract;
                case 0xFFAA: return io::KeyboardButton::NumMultiply;
                case 0xFFAF: return io::KeyboardButton::NumDivide;
                case 0xFFAE: return io::KeyboardButton::NumDecimal;
                case 0xFF8D: return io::KeyboardButton::NumEnter;
                case 0xFF80: return io::KeyboardButton::Space;

                default: return io::KeyboardButton::NONE;
            }
        }

        uint32 KeySymToChar(uint32 keysym,uint16 state)
        {
            const bool shift=(state&XCB_MOD_MASK_SHIFT)!=0;
            const bool lock=(state&XCB_MOD_MASK_LOCK)!=0;

            keysym=ResolveKeypadKeysym(keysym,lock);

            if(keysym>='a'&&keysym<='z')
                return (shift!=lock)?(keysym-0x20):keysym;

            if(keysym>='A'&&keysym<='Z')
                return (shift==lock)?keysym:(keysym+0x20);

            if(keysym>='0'&&keysym<='9')
                return shift?ShiftedKeysym(keysym):keysym;

            if(keysym>=0xFFB0&&keysym<=0xFFB9)
                return lock?('0'+(keysym-0xFFB0)):0;

            if(keysym>=0x20&&keysym<=0x7E)
                return shift?ShiftedKeysym(keysym):keysym;

            switch(keysym)
            {
                case 0xFF08: return '\b';
                case 0xFF09: return '\t';
                case 0xFF0D:
                case 0xFF8D: return '\r';
                case 0xFF1B: return 0x1B;
                case 0xFF80: return ' ';
                case 0xFFAB: return '+';
                case 0xFFAD: return '-';
                case 0xFFAA: return '*';
                case 0xFFAF: return '/';
                case 0xFFAE: return '.';
                case 0xFFBD: return '=';

                default: return 0;
            }
        }
    }//namespace

    bool XCBWindow::InitConnection()
    {
        int scr=0;
        xcb_connection_t *conn=xcb_connect(nullptr,&scr);

        if(!conn)
            return(false);

        if(xcb_connection_has_error(conn))
        {
            xcb_disconnect(conn);
            return(false);
        }

        const xcb_setup_t *setup=xcb_get_setup(conn);

        if(!setup)
        {
            xcb_disconnect(conn);
            return(false);
        }

        xcb_screen_iterator_t iter=xcb_setup_roots_iterator(setup);

        for(int i=0;i<scr&&iter.rem>0;++i)
            xcb_screen_next(&iter);

        if(iter.rem<=0||!iter.data)
        {
            xcb_disconnect(conn);
            return(false);
        }

        connection=conn;
        screen=iter.data;
        return(true);
    }

    xcb_atom_t XCBWindow::InternAtom(const char *name,bool only_if_exists)
    {
        if(!connection||!name)
            return(XCB_ATOM_NONE);

        const uint16 name_len=(uint16)strlen(name);
        xcb_intern_atom_cookie_t cookie=xcb_intern_atom(connection,only_if_exists?1:0,name_len,name);
        xcb_intern_atom_reply_t *reply=xcb_intern_atom_reply(connection,cookie,nullptr);

        if(!reply)
            return(XCB_ATOM_NONE);

        const xcb_atom_t atom=reply->atom;
        free(reply);
        return(atom);
    }

    bool XCBWindow::InitAtoms()
    {
        atom_wm_protocols=InternAtom("WM_PROTOCOLS",false);
        atom_wm_delete_window=InternAtom("WM_DELETE_WINDOW",false);

        if(atom_wm_protocols==XCB_ATOM_NONE||atom_wm_delete_window==XCB_ATOM_NONE)
            return(false);

        atom_wm_change_state=InternAtom("WM_CHANGE_STATE",false);
        atom_net_wm_name=InternAtom("_NET_WM_NAME",false);
        atom_utf8_string=InternAtom("UTF8_STRING",false);
        atom_net_wm_state=InternAtom("_NET_WM_STATE",false);
        atom_net_wm_state_hidden=InternAtom("_NET_WM_STATE_HIDDEN",false);
        atom_net_wm_state_maximized_vert=InternAtom("_NET_WM_STATE_MAXIMIZED_VERT",false);
        atom_net_wm_state_maximized_horz=InternAtom("_NET_WM_STATE_MAXIMIZED_HORZ",false);
        return(true);
    }

    void XCBWindow::LoadKeyboardMapping()
    {
        mem_zero(key_syms);

        if(!connection||xcb_connection_has_error(connection))
            return;

        const xcb_setup_t *setup=xcb_get_setup(connection);

        if(!setup||setup->max_keycode<setup->min_keycode)
            return;

        const uint8 min_keycode=setup->min_keycode;
        const uint8 max_keycode=setup->max_keycode;
        const uint8 keycode_count=(uint8)(max_keycode-min_keycode+1);

        xcb_get_keyboard_mapping_cookie_t cookie=xcb_get_keyboard_mapping(connection,min_keycode,keycode_count);
        xcb_get_keyboard_mapping_reply_t *reply=xcb_get_keyboard_mapping_reply(connection,cookie,nullptr);

        if(!reply)
            return;

        const uint8 keysyms_per_keycode=reply->keysyms_per_keycode;
        const uint32 keysym_count=xcb_get_keyboard_mapping_keysyms_length(reply);

        if(keysyms_per_keycode>0)
        {
            const xcb_keysym_t *keysyms=xcb_get_keyboard_mapping_keysyms(reply);
            const uint32 keycode_total=keysym_count/keysyms_per_keycode;

            for(uint32 i=0;i<keycode_total&&i<keycode_count;++i)
            {
                const uint32 keycode=min_keycode+i;

                if(keycode>=256)
                    break;

                key_syms[keycode]=keysyms[i*keysyms_per_keycode];
            }
        }

        free(reply);
    }

    void XCBWindow::ReleaseResources()
    {
        if(connection)
        {
            if(window!=XCB_WINDOW_NONE&&!xcb_connection_has_error(connection))
            {
                xcb_destroy_window(connection,window);
                xcb_flush(connection);
            }

            xcb_disconnect(connection);
        }

        connection=nullptr;
        screen=nullptr;
        window=XCB_WINDOW_NONE;

        atom_wm_protocols=XCB_ATOM_NONE;
        atom_wm_delete_window=XCB_ATOM_NONE;
        atom_wm_change_state=XCB_ATOM_NONE;
        atom_net_wm_name=XCB_ATOM_NONE;
        atom_utf8_string=XCB_ATOM_NONE;
        atom_net_wm_state=XCB_ATOM_NONE;
        atom_net_wm_state_hidden=XCB_ATOM_NONE;
        atom_net_wm_state_maximized_vert=XCB_ATOM_NONE;
        atom_net_wm_state_maximized_horz=XCB_ATOM_NONE;
        mem_zero(key_syms);
    }

    XCBWindow::XCBWindow(const OSString &wn):Window(wn)
    {
        connection=nullptr;
        screen=nullptr;
        window=XCB_WINDOW_NONE;

        atom_wm_protocols=XCB_ATOM_NONE;
        atom_wm_delete_window=XCB_ATOM_NONE;
        atom_wm_change_state=XCB_ATOM_NONE;
        atom_net_wm_name=XCB_ATOM_NONE;
        atom_utf8_string=XCB_ATOM_NONE;
        atom_net_wm_state=XCB_ATOM_NONE;
        atom_net_wm_state_hidden=XCB_ATOM_NONE;
        atom_net_wm_state_maximized_vert=XCB_ATOM_NONE;
        atom_net_wm_state_maximized_horz=XCB_ATOM_NONE;
        mem_zero(key_syms);
    }

    XCBWindow::~XCBWindow()
    {
        Close();
    }

    bool XCBWindow::Create(uint w,uint h)
    {
        if(w==0||h==0||w>0xFFFF||h>0xFFFF)
            return(false);

        if(connection||window!=XCB_WINDOW_NONE)
            return(false);

        if(!InitConnection())
        {
            Close();
            return(false);
        }

        if(!InitAtoms())
        {
            Close();
            return(false);
        }

        const xcb_window_t new_window=xcb_generate_id(connection);

        if(new_window==XCB_WINDOW_NONE)
        {
            Close();
            return(false);
        }

        const uint32_t event_mask=XCB_EVENT_MASK_EXPOSURE
                                 |XCB_EVENT_MASK_STRUCTURE_NOTIFY
                                 |XCB_EVENT_MASK_FOCUS_CHANGE
                                 |XCB_EVENT_MASK_KEY_PRESS
                                 |XCB_EVENT_MASK_KEY_RELEASE
                                 |XCB_EVENT_MASK_BUTTON_PRESS
                                 |XCB_EVENT_MASK_BUTTON_RELEASE
                                 |XCB_EVENT_MASK_POINTER_MOTION
                                 |XCB_EVENT_MASK_PROPERTY_CHANGE;

        uint32_t value_mask=XCB_CW_BACK_PIXEL|XCB_CW_EVENT_MASK;
        uint32_t value_list[2];

        value_list[0]=screen->black_pixel;
        value_list[1]=event_mask;

        xcb_void_cookie_t create_cookie=xcb_create_window_checked(connection,
                                                                  XCB_COPY_FROM_PARENT,
                                                                  new_window,
                                                                  screen->root,
                                                                  0,0,
                                                                  (uint16_t)w,(uint16_t)h,
                                                                  0,
                                                                  XCB_WINDOW_CLASS_INPUT_OUTPUT,
                                                                  screen->root_visual,
                                                                  value_mask,
                                                                  value_list);

        xcb_generic_error_t *error=xcb_request_check(connection,create_cookie);

        if(error)
        {
            free(error);
            Close();
            return(false);
        }

        if(xcb_connection_has_error(connection))
        {
            Close();
            return(false);
        }

        window=new_window;

        if(!CheckVoidCookie(connection,xcb_change_property_checked(connection,
                                                                    XCB_PROP_MODE_REPLACE,
                                                                    window,
                                                                    atom_wm_protocols,
                                                                    XCB_ATOM_ATOM,
                                                                    32,
                                                                    1,
                                                                    &atom_wm_delete_window)))
        {
            Close();
            return(false);
        }

        SetCaption(win_name);

        uint32_t coords[2];

        coords[0]=(screen->width_in_pixels>w)?((screen->width_in_pixels-w)/2):0;
        coords[1]=(screen->height_in_pixels>h)?((screen->height_in_pixels-h)/2):0;

        if(!CheckVoidCookie(connection,xcb_configure_window_checked(connection,
                                                                     window,
                                                                     XCB_CONFIG_WINDOW_X|XCB_CONFIG_WINDOW_Y,
                                                                     coords)))
        {
            Close();
            return(false);
        }

        if(!CheckVoidCookie(connection,xcb_map_window_checked(connection,window)))
        {
            Close();
            return(false);
        }

        xcb_flush(connection);
        LoadKeyboardMapping();

        if(xcb_connection_has_error(connection))
        {
            Close();
            return(false);
        }

        width=w;
        height=h;
        full_screen=false;
        active=false;
        is_close=false;
        is_min=false;

        io::WindowEventData wed;
        wed.data=0;
        wed.width=(uint16)w;
        wed.height=(uint16)h;
        SendWindowEvent((uint16)io::WindowEventID::Create,wed.data);
        return(true);
    }

    void XCBWindow::Close()
    {
        ReleaseResources();

        width=0;
        height=0;
        full_screen=false;
        active=false;
        is_close=true;
        is_min=false;
    }

    void XCBWindow::SendWindowEvent(uint16 id,uint64 data)
    {
        io::EventHeader header{};
        header.type=io::InputEventSource::Window;
        header.index=0;
        header.id=id;
        OnEvent(header,data);
    }

    void XCBWindow::SendKeyboardEvent(uint16 id,uint32 key,char ch)
    {
        io::KeyboardEventData ked;
        ked.data=0;

        if(id==(uint16)io::KeyboardEventID::Char)
            ked.ch=ch;
        else
            ked.key=key;

        io::EventHeader header{};
        header.type=io::InputEventSource::Keyboard;
        header.index=0;
        header.id=id;
        OnEvent(header,ked.data);
    }

    void XCBWindow::SendMouseEvent(uint8 action,int16 x,int16 y,uint8 button)
    {
        io::MouseEventData med;
        med.data=0;
        med.x=x;
        med.y=y;
        med.button=button;
        med.action=action;

        io::EventHeader header{};
        header.type=io::InputEventSource::Mouse;
        header.index=0;
        header.id=action;
        OnEvent(header,med.data);
    }

    void XCBWindow::SetCaption(const OSString &caption)
    {
        win_name=caption;

        if(!connection||window==XCB_WINDOW_NONE||xcb_connection_has_error(connection))
            return;

        const char *title=caption.c_str();

        if(!title)
            title="";

        const uint32 title_len=(uint32)strlen(title);

        xcb_change_property(connection,
                            XCB_PROP_MODE_REPLACE,
                            window,
                            XCB_ATOM_WM_NAME,
                            XCB_ATOM_STRING,
                            8,
                            title_len,
                            title);

        if(atom_net_wm_name!=XCB_ATOM_NONE&&atom_utf8_string!=XCB_ATOM_NONE)
        {
            xcb_change_property(connection,
                                XCB_PROP_MODE_REPLACE,
                                window,
                                atom_net_wm_name,
                                atom_utf8_string,
                                8,
                                title_len,
                                title);
        }

        xcb_flush(connection);
    }

    void XCBWindow::Show()
    {
        if(!connection||window==XCB_WINDOW_NONE||xcb_connection_has_error(connection))
            return;

        xcb_map_window(connection,window);
        xcb_flush(connection);
    }

    void XCBWindow::Hide()
    {
        if(!connection||window==XCB_WINDOW_NONE||xcb_connection_has_error(connection))
            return;

        xcb_unmap_window(connection,window);
        xcb_flush(connection);
    }

    void XCBWindow::ToMinWindow()
    {
        if(full_screen||!connection||!screen||window==XCB_WINDOW_NONE||atom_wm_change_state==XCB_ATOM_NONE||xcb_connection_has_error(connection))
            return;

        xcb_client_message_event_t event{};
        event.response_type=XCB_CLIENT_MESSAGE;
        event.format=32;
        event.window=window;
        event.type=atom_wm_change_state;
        event.data.data32[0]=3;

        xcb_send_event(connection,
                       0,
                       screen->root,
                       XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                       reinterpret_cast<const char *>(&event));
        xcb_flush(connection);
    }

    void XCBWindow::ToMaxWindow()
    {
        if(full_screen||!connection||!screen||window==XCB_WINDOW_NONE||xcb_connection_has_error(connection))
            return;

        if(atom_net_wm_state==XCB_ATOM_NONE||atom_net_wm_state_maximized_vert==XCB_ATOM_NONE||atom_net_wm_state_maximized_horz==XCB_ATOM_NONE)
            return;

        xcb_client_message_event_t event{};
        event.response_type=XCB_CLIENT_MESSAGE;
        event.format=32;
        event.window=window;
        event.type=atom_net_wm_state;
        event.data.data32[0]=1;
        event.data.data32[1]=atom_net_wm_state_maximized_vert;
        event.data.data32[2]=atom_net_wm_state_maximized_horz;
        event.data.data32[3]=1;

        xcb_send_event(connection,
                       0,
                       screen->root,
                       XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                       reinterpret_cast<const char *>(&event));
        xcb_flush(connection);
    }

    void XCBWindow::HandleConnectionLost()
    {
        const bool notify=!is_close;

        Close();

        if(notify)
        {
            io::WindowEventData wed;
            wed.data=0;
            SendWindowEvent((uint16)io::WindowEventID::Close,wed.data);
        }
    }

    void XCBWindow::DispatchEvent(const xcb_generic_event_t *event)
    {
        if(!event)
            return;

        const uint8 response=event->response_type&0x7F;

        if(response==0)
            return;

        switch(response)
        {
            case XCB_EXPOSE:
            case XCB_MAP_NOTIFY:
            case XCB_UNMAP_NOTIFY:
                return;

            case XCB_CONFIGURE_NOTIFY:
            {
                const xcb_configure_notify_event_t *ev=(const xcb_configure_notify_event_t *)event;

                if(ev->event!=window||ev->window!=window)
                    return;

                if((uint)ev->width!=width||(uint)ev->height!=height)
                {
                    io::WindowEventData wed;
                    wed.data=0;
                    wed.width=ev->width;
                    wed.height=ev->height;
                    SendWindowEvent((uint16)io::WindowEventID::Resize,wed.data);
                }
                return;
            }

            case XCB_FOCUS_IN:
            {
                const xcb_focus_in_event_t *ev=(const xcb_focus_in_event_t *)event;

                if(ev->event!=window||ev->detail==XCB_NOTIFY_DETAIL_INFERIOR)
                    return;

                if(!active)
                {
                    io::WindowEventData wed;
                    wed.data=0;
                    wed.active=true;
                    SendWindowEvent((uint16)io::WindowEventID::Active,wed.data);
                }
                return;
            }

            case XCB_FOCUS_OUT:
            {
                const xcb_focus_out_event_t *ev=(const xcb_focus_out_event_t *)event;

                if(ev->event!=window||ev->detail==XCB_NOTIFY_DETAIL_INFERIOR)
                    return;

                if(active)
                {
                    io::WindowEventData wed;
                    wed.data=0;
                    wed.active=false;
                    SendWindowEvent((uint16)io::WindowEventID::Active,wed.data);
                }
                return;
            }

            case XCB_CLIENT_MESSAGE:
            {
                const xcb_client_message_event_t *ev=(const xcb_client_message_event_t *)event;

                if(ev->window!=window)
                    return;

                if(ev->format==32&&ev->type==atom_wm_protocols&&ev->data.data32[0]==atom_wm_delete_window)
                {
                    if(!is_close)
                    {
                        io::WindowEventData wed;
                        wed.data=0;
                        SendWindowEvent((uint16)io::WindowEventID::Close,wed.data);
                    }
                }
                return;
            }

            case XCB_DESTROY_NOTIFY:
            {
                const xcb_destroy_notify_event_t *ev=(const xcb_destroy_notify_event_t *)event;

                if(ev->event!=window||ev->window!=window)
                    return;

                window=XCB_WINDOW_NONE;

                if(!is_close)
                {
                    io::WindowEventData wed;
                    wed.data=0;
                    SendWindowEvent((uint16)io::WindowEventID::Close,wed.data);
                }
                return;
            }

            case XCB_PROPERTY_NOTIFY:
            {
                const xcb_property_notify_event_t *ev=(const xcb_property_notify_event_t *)event;

                if(ev->window!=window||ev->atom!=atom_net_wm_state||atom_net_wm_state_hidden==XCB_ATOM_NONE)
                    return;

                xcb_get_property_cookie_t cookie=xcb_get_property(connection,
                                                                  0,
                                                                  window,
                                                                  atom_net_wm_state,
                                                                  XCB_ATOM_ATOM,
                                                                  0,
                                                                  32);
                xcb_get_property_reply_t *reply=xcb_get_property_reply(connection,cookie,nullptr);

                if(!reply)
                    return;

                bool hidden=false;

                if(reply->format==32)
                {
                    const uint32 value_len=xcb_get_property_value_length(reply)/sizeof(xcb_atom_t);
                    const xcb_atom_t *atoms=(const xcb_atom_t *)xcb_get_property_value(reply);

                    for(uint32 i=0;i<value_len;++i)
                    {
                        if(atoms[i]==atom_net_wm_state_hidden)
                        {
                            hidden=true;
                            break;
                        }
                    }
                }

                free(reply);
                is_min=hidden;
                return;
            }

            case XCB_KEY_PRESS:
            case XCB_KEY_RELEASE:
            {
                const xcb_key_press_event_t *ev=(const xcb_key_press_event_t *)event;

                if(ev->event!=window)
                    return;

                const uint32 keysym=key_syms[ev->detail];
                const io::KeyboardButton button=KeySymToButton(keysym,ev->state);

                if(button==io::KeyboardButton::NONE)
                    return;

                const bool pressed=(response==XCB_KEY_PRESS);

                SendKeyboardEvent((uint16)(pressed?io::KeyboardEventID::Pressed:io::KeyboardEventID::Released),
                                  (uint32)button,
                                  0);

                if(pressed&&!is_close)
                {
                    const uint32 ch=KeySymToChar(keysym,ev->state);

                    if(ch>0&&ch<=0x7F)
                        SendKeyboardEvent((uint16)io::KeyboardEventID::Char,0,(char)ch);
                }
                return;
            }

            case XCB_BUTTON_PRESS:
            case XCB_BUTTON_RELEASE:
            {
                const xcb_button_press_event_t *ev=(const xcb_button_press_event_t *)event;

                if(ev->event!=window)
                    return;

                const bool pressed=(response==XCB_BUTTON_PRESS);
                const uint8 detail=ev->detail;
                const int16_t x=ev->event_x;
                const int16_t y=ev->event_y;

                if(detail>=4&&detail<=7)
                {
                    if(!pressed)
                        return;

                    if(detail==4)
                        SendMouseEvent((uint8)io::MouseAction::Wheel,0,1,(uint8)io::MouseButton::None);
                    else if(detail==5)
                        SendMouseEvent((uint8)io::MouseAction::Wheel,0,-1,(uint8)io::MouseButton::None);
                    else if(detail==6)
                        SendMouseEvent((uint8)io::MouseAction::Wheel,-1,0,(uint8)io::MouseButton::None);
                    else
                        SendMouseEvent((uint8)io::MouseAction::Wheel,1,0,(uint8)io::MouseButton::None);

                    return;
                }

                io::MouseButton button=io::MouseButton::None;

                switch(detail)
                {
                    case 1: button=io::MouseButton::Left;break;
                    case 2: button=io::MouseButton::Mid;break;
                    case 3: button=io::MouseButton::Right;break;
                    case 8: button=io::MouseButton::X1;break;
                    case 9: button=io::MouseButton::X2;break;
                    default: return;
                }

                SendMouseEvent((uint8)(pressed?io::MouseAction::Pressed:io::MouseAction::Released),
                               x,
                               y,
                               (uint8)button);
                return;
            }

            case XCB_MOTION_NOTIFY:
            {
                const xcb_motion_notify_event_t *ev=(const xcb_motion_notify_event_t *)event;

                if(ev->event!=window)
                    return;

                SendMouseEvent((uint8)io::MouseAction::Move,
                               ev->event_x,
                               ev->event_y,
                               (uint8)io::MouseButton::None);
                return;
            }

            default:
                return;
        }
    }

    bool XCBWindow::MessageProc()
    {
        if(!connection||window==XCB_WINDOW_NONE)
            return(false);

        if(xcb_connection_has_error(connection))
        {
            HandleConnectionLost();
            return(false);
        }

        xcb_generic_event_t *event=xcb_poll_for_event(connection);

        if(!event)
        {
            if(xcb_connection_has_error(connection))
                HandleConnectionLost();

            return(false);
        }

        DispatchEvent(event);
        free(event);
        return(true);
    }

    bool XCBWindow::WaitMessage()
    {
        if(!connection||window==XCB_WINDOW_NONE)
            return(false);

        if(xcb_connection_has_error(connection))
        {
            HandleConnectionLost();
            return(false);
        }

        xcb_generic_event_t *event=xcb_wait_for_event(connection);

        if(!event)
        {
            HandleConnectionLost();
            return(false);
        }

        DispatchEvent(event);
        free(event);
        return(true);
    }

    Window *CreateRenderWindow(const OSString &win_name)
    {
        return(new XCBWindow(win_name));
    }

    void InitNativeWindowSystem(){}
}//namespace hgl
