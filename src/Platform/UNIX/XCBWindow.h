#pragma once

#include<hgl/platform/Window.h>
#include<xcb/xcb.h>
namespace hgl
{
    class XCBWindow final:public Window
    {
        xcb_connection_t *connection;
        xcb_screen_t *screen;
        xcb_window_t window;

        xcb_atom_t atom_wm_protocols;
        xcb_atom_t atom_wm_delete_window;
        xcb_atom_t atom_wm_change_state;
        xcb_atom_t atom_net_wm_name;
        xcb_atom_t atom_utf8_string;
        xcb_atom_t atom_net_wm_state;
        xcb_atom_t atom_net_wm_state_hidden;
        xcb_atom_t atom_net_wm_state_maximized_vert;
        xcb_atom_t atom_net_wm_state_maximized_horz;

        uint32 key_syms[256];

    private:

        bool InitConnection();
        bool InitAtoms();
        xcb_atom_t InternAtom(const char *name,bool only_if_exists);
        void LoadKeyboardMapping();
        void ReleaseResources();

        void SendWindowEvent(uint16 id,uint64 data);
        void SendKeyboardEvent(uint16 id,uint32 key,char ch);
        void SendMouseEvent(uint8 action,int16 x,int16 y,uint8 button);
        void DispatchEvent(const xcb_generic_event_t *event);
        void HandleConnectionLost();

    public:

        XCBWindow(const OSString &wn);
        ~XCBWindow() override;

        bool Create(uint w,uint h)override;
        bool Create(uint,uint,uint)override{return(false);}
        void Close()override;

        xcb_connection_t *GetConnection()const{return connection;}
        xcb_screen_t *GetScreen()const{return screen;}
        xcb_window_t GetWindow()const{return window;}

        void *GetNativeHandle()const override
        {
            return(reinterpret_cast<void *>(uintptr_t(window)));
        }
        void *GetNativeDisplay()const override{return(connection);}

        void SetCaption(const OSString &caption) override;

        void Show()override;
        void Hide()override;

        void ToMinWindow() override;
        void ToMaxWindow() override;

        bool MessageProc() override;
        bool WaitMessage() override;
    };//class XCBWindow:public Window
}//namespace hgl

