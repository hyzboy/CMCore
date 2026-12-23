#include<hgl/plugin/ExternalPlugIn.h>
#include<hgl/plugin/PlugInInterface.h>

namespace hgl
{
    ExternalPlugIn::ExternalPlugIn()
    {
        status=PlugInStatus::NONE;
        pi_module=nullptr;
        plugin_interface=nullptr;
    }

    ExternalPlugIn::~ExternalPlugIn()
    {
        this->Free();
    }

    void ExternalPlugIn::Free()
    {
        if(!pi_module)return;

        if(plugin_interface->ClosePlugIn)
            plugin_interface->ClosePlugIn();

        plugin_interface=nullptr;

        delete pi_module;
        pi_module=nullptr;

        status=PlugInStatus::NO_LOAD;
    }

    bool ExternalPlugIn::Load(const OSString &pn,const OSString &fn)
    {
        if(pi_module)
            return(true);

        if(status==PlugInStatus::LOAD_FAILED)       //过去是加载失败
            return(false);                          //直接拒绝加载

        pi_module=LoadExternalModule(fn.c_str());

        if(pi_module)
        {
            InitPlugInPROC init_proc=(InitPlugInPROC)pi_module->GetFunc("InitPlugIn");

            if(init_proc!=nullptr)
            {
                plugin_interface=init_proc();

                if(plugin_interface
                 &&plugin_interface->GetVersion
                 &&plugin_interface->GetIntro
                 &&plugin_interface->GetInterface)
                {
                    status=PlugInStatus::COMPLETE;

                    name    =pn;
                    filename=fn;

                    ver     =plugin_interface->GetVersion();
                    intro   =plugin_interface->GetIntro();
                    return(true);
                }

                //初始化已成功返回接口，但接口不完整；若提供了关闭回调，仍须在卸载模块前成对调用
                if(plugin_interface && plugin_interface->ClosePlugIn)
                    plugin_interface->ClosePlugIn();
            }

            delete pi_module;
            pi_module=nullptr;
        }

        status=PlugInStatus::LOAD_FAILED;
        return(false);
    }

    bool ExternalPlugIn::GetInterface(uint ver,void *interface_data)
    {
        if(!plugin_interface)return(false);

        if(!plugin_interface->GetInterface)
            return(false);

        return plugin_interface->GetInterface(ver,interface_data);
    }

    bool ExternalPlugIn::GetCapability(uint id,void *data)
    {
        if(!plugin_interface)return(false);

        if(!plugin_interface->GetCapability)
            return(false);

        return plugin_interface->GetCapability(uint32(id),data);
    }
}//namespace hgl
