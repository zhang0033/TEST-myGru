#include <stdio.h>
#include <locale.h>
#include <string.h>/************************************************************************/
#include "beps.h"
#include "soil.h"

/************************************************************************/
VcmaxData *vcmax_table = NULL;
int vcmax_count = 0;
int use_external_vcmax = 0;
/********************************************************************************************/
// 读取当前时间步Vcmax的函数
void read_current_step_vcmax(int jday, int rstep, int param_id, double* current_vcmax) {
    char vcmax_filename[100];

        sprintf(vcmax_filename, "D:/AAALearning/BEPS_model/beps_model_one_para/ENKF/vc_current_step_%03d.txt", param_id);
        FILE *vcmax_file = fopen(vcmax_filename, "r");

        if (vcmax_file != NULL) {
            int file_doy, file_hod;
            double file_vcmax;

            // 直接读取三列数据，没有表头
            if (fscanf(vcmax_file, "%d %d %lf", &file_doy, &file_hod, &file_vcmax) == 3) {
                if (file_doy == jday && file_hod == rstep) {
                    *current_vcmax = file_vcmax;
                    fclose(vcmax_file);
                    printf("Using external Vcmax: %.2f (DOY:%d, HOD:%d)\n", file_vcmax, jday, rstep, param_id);
                    return;
                }
            fclose(vcmax_file);
        }
    }

    // 如果没有找到匹配的文件，使用默认值
    *current_vcmax = -1.0;
}

// 获取当前Vcmax的函数
double get_current_vcmax(int jday, int rstep, int param_id) {
    double current_vcmax;
    read_current_step_vcmax(jday, rstep, param_id, &current_vcmax);
    return current_vcmax;
}
/******************************************************************************************/
int main(int argc, char *argv[]) {

    // 设置locale为C，避免乱码
    setlocale(LC_ALL, "C");

    int jday, rstep, dd, tt, flag, i;
    int landcover, soil_type;
    float lai_p[366];
    float lon, lat, nppyr, lai_yr;
    float lcv, stypev, stv, swv, sdpv;
    float ccdv, cssdv, csmdv, cfsdv, cfmdv, csmv, cmv, csv, cpv;
    float rv, tv, hv, pv, wv, civ, jj;
    float m_rad[366][25], m_tem[366][25], m_hum[366][25], m_pre[366][25], m_wind[366][25], m_j[366][25];
    //    float m_rad[366][25], m_tem[366][25], m_hum[366][25], m_pre[366][25], m_wind[366][25], m_j[366][25];
    double tem, hum, st, sw, snowdepth, temp_soil1, temp_soil[layer + 1];
    double Ccd[5], Cssd[5], Csmd[5], Cfsd[5], Cfmd[5], Csm[5], Cm[5], Cs[5], Cp[5];
    double lai, clumping;
    // 新改变的部分
    int param_id;
//    char temp_dir[256] = ""; // 存储临时文件目录

    char inp_dir[100], oup_dir[100], site[33], lc_fn[100], cp_fn[100], lai_fn[100], me_fn[100], outp_fn[100];
    FILE *lc_ptr, *cp_ptr, *laif_ptr, *me_ptr, *outp_ptr;

    FILE *bbparam_ptr;
    char bbparam_fn[100];
    float gs_mv, gs_bv, vcmaxv;
    double gs_m, gs_b, vcmax;

    double es, esd;
    double theta_vfc[layer + 1], theta_vwp[layer + 1], thermal_s[layer + 1];
    double psi_sat[layer + 1], bb[layer + 1], fei[layer + 1];
    double Ksat[layer + 1], theta[layer + 1];
    double coef[100];
    double CosZs;
    double parameter[50];

    double var_o[40], var_n[40];
    double v2last[40];
    double outp[10], total[10];

    struct climatedata *meteo;
    struct results *mid_res;
    struct Soil *p_soil;


    ///声明动态数组
    meteo = (struct climatedata *) malloc(366 * sizeof(struct climatedata));
    mid_res = (struct results *) malloc(366 * sizeof(struct results));
    p_soil = (struct Soil *) malloc(sizeof(struct Soil));

    ///设置输入输出目录
    // Input
    char year[10], location[30];
    sprintf(year, argv[1]);
//    sprintf(inp_dir, "E:/EC/GOME2_station/inputSites/GOMEinstance/%s",year);
    sprintf(inp_dir, "E:/EC/GOME2_station/inputSites/%s", year);

    sprintf(location, argv[2]); // location

    param_id = atoi(argv[3]);   // 新增：获取参数组合ID

    sprintf(lc_fn, "E:/EC/GOME2_station/inputSites/%s/%s_%s_data1.txt", year, year, location); // basic info
    sprintf(lai_fn, "%s/%s_%s_lai.txt", inp_dir, year, location); // daily leaf area index
//    sprintf(me_fn, "%s_%s_meteo.txt",year, location); // hourly meteor. data
//    sprintf(me_fn, "%s/%s_%s_meteo.txt", inp_dir,year, location); // hourly meteor. data

    char meteo_withJ_fn[256];
//    if (argc >= 5) {
//            printf(" %s\n", argv[4]);
//            printf(" %s,%s\n", argv[1], argv[2]);
    // 使用固定格式: {year}_{row}_{col}_meteo_withJ.txt
    sprintf(meteo_withJ_fn, "D:/BEPS_temp/instance/%s/%s_%s_meteo.txt", year, year, argv[2]);
//    }
//        else {
//            sprintf(meteo_withJ_fn, "%s/%d_%s_meteo.txt", inp_dir, year, location);
//        }

// 统一路径分隔符
    for (int i = 0; meteo_withJ_fn[i]; i++) {
        if (meteo_withJ_fn[i] == '/') meteo_withJ_fn[i] = '\\';
    }

    // 打开带J值的气象文件
    FILE *me_withJ_ptr = fopen(meteo_withJ_fn, "r");
    if (me_withJ_ptr == NULL) {
        perror("fopen not results");
        exit(1);
    }

    // Output
//    sprintf(oup_dir, "D:/AAALearning/BEPS_model/beps_model_one_para/output/%s",year);
    sprintf(oup_dir, "D:/AAALearning/BEPS_model/beps_model_one_para/output_instant/%s", year);
    sprintf(outp_fn, "%s/%s_%s_beps_%d.txt", oup_dir, year, location, param_id);
    //设置所有的精度到0
    for (i = 0; i <= 10; i++) total[i] = 0;

    //打开基本信息文件
    if ((lc_ptr = fopen(lc_fn, "r")) == NULL)
    {
        printf("\nUnable to open data1 file (basic info), File path: %s,exiting program...\n", lc_fn);
        exit(0);
    }
    //读取二氧化碳数据

    double CO2_air;char CO2_fn[60];FILE *CO2_ptr;
    sprintf(CO2_fn,"D:/AAALearning/BEPS_model/beps_model_one_para/instant_CO2/%s.txt",year);
    if ((CO2_ptr=fopen(CO2_fn,"r"))==NULL)
    {
        printf("\nUnable to open CO2 file, exiting program...\n");
        exit(0);

    }
    fscanf(CO2_ptr,"%lf",&CO2_air);
    fclose(CO2_ptr);

    // 读取经纬度
    fscanf(lc_ptr,"%f  %f ",&lon,&lat);
    //读取LC和CI for each pix
    fscanf(lc_ptr,"%f  %f ",&lcv,&civ);
    landcover=(int)lcv;
    clumping=civ;
    // 读取土壤质地 for each pix
    fscanf(lc_ptr,"%f ",&stypev);
    soil_type=(int)stypev;
    // 读取土壤温度数据 for each pix
    fscanf(lc_ptr,"%f ",&stv);
    st=stv;
//    stv= stv-273.15;
    // 读取土壤水分数据 for each pix
    fscanf(lc_ptr,"%f ",&swv);
    sw=swv;
    // 读取雪深 for each pix
    fscanf(lc_ptr,"%f ",&sdpv);
    snowdepth=sdpv;

    // 关闭基本信息文件
    fclose(lc_ptr);

    // 打开LAI文件
    if ((laif_ptr=fopen(lai_fn, "r")) == NULL)
    {
        printf("\n Unable to open lai file, exiting program...\n\n");
        exit(0);
    }

    // 打开气象数据文件
    if ((me_withJ_ptr=fopen(meteo_withJ_fn, "r")) == NULL)
    {
        printf("\n Unable to open meteor. file, exiting program...\n");
        exit(0);
    }
    int jday_all;
    int year_true=atoi(year);
    if (year_true==2004|year_true==2008|year_true==2012)
    {
        jday_all=366;
    }
    else
    {
        jday_all=365;
    }
    //读取日LAI和小时级的气象数据
    for (jday=1; jday<=jday_all; jday++)
    {
        fscanf(laif_ptr," %f \n",&lai_p[jday]); // for fixed Vcmax
        for (rstep=1;rstep<=24;rstep++)
        {

            fscanf(me_withJ_ptr,"%d %d %f %f %f %f %f %f \n",&dd,&tt,&rv,&tv,&hv,&pv,&wv,&jj);
            m_rad[jday-1][rstep-1]=(float)rv;
            m_tem[jday-1][rstep-1]=(float)tv;
            m_hum[jday-1][rstep-1]=(float)hv;
            m_pre[jday-1][rstep-1]=(float)pv/1000; // convert precipitation mm/h to m/h  后面会除3600
            m_wind[jday-1][rstep-1]=(float)wv;
            m_j[jday-1][rstep-1]=(float)jj;
        }  // 结束小时循环
    }  // 结束日循环
    // 关闭文件
    fclose(laif_ptr);
    fclose(me_withJ_ptr);
    // 根据LC读取参数
    readparam(landcover,parameter);
//    parameter[36]=40;      //固定参数vcmax
    // 添加对 q 和 w 参数的读取（存入 parameter[48] 和 parameter[49]）
    FILE *fp_qw = fopen("qw_params_EBF.txt", "r");
    if (fp_qw != NULL) {
        double q_tmp, w_tmp;
        if (fscanf(fp_qw, "%lf %lf", &q_tmp, &w_tmp) == 2) {
            parameter[48] = q_tmp;
            parameter[49] = w_tmp;
        }
        fclose(fp_qw);
    } else {
        // 如果找不到文件，给默认值
        parameter[48] = 14.2;
        parameter[49] = 2.39;
    }

    // 打开输出文件
    if ((outp_ptr=fopen(outp_fn, "w")) == NULL)
    {
        printf("\nUnable to open file <%s>,  exiting ...\n",outp_fn);
        exit(0);
    }
    /*** 开始主要的模拟  ***/
    printf("simulation under progress...\n");
    //开始日循环
    for (jday=1; jday<=jday_all; jday++)
    {

        /***** 重新计算 LAI 并更新CI*****/

        lai=lai_p[jday]*parameter[2]/clumping; //parameters[2]是该植被类型的CI,校正LAI,lai_p是输入的每日LAI

        //printf("%d, %f\n", jday,lai); // 过程中检查
        // 小时循环开始
        for (rstep=0;rstep<24;rstep++)
        {
            if (jday==1 && rstep==0)  flag=0;
            else 	flag=1;

            meteo->Srad = m_rad[jday-1][rstep];
            meteo->temp = m_tem[jday-1][rstep];
            meteo->rain = m_pre[jday-1][rstep];
            meteo->wind = m_wind[jday-1][rstep];
            meteo->my_j = m_j[jday-1][rstep];
//            printf("Debug: main.c meteo->my_j = %f\n", meteo->my_j);
            meteo->LR = -200.0;   //  -200.0 表示没有测量到长波辐射，该值稍后计算

            tem = m_tem[jday-1][rstep];
            hum = m_hum[jday-1][rstep]; //相对湿度

            meteo->rh = hum;  // 读取相对湿度时，百分比

            if(flag == 0)  // 对于第一个时间步，初始化 var。
            {

                /****初始化土壤条件，读取土壤参数并设置深度*****/
                Init_Soil_Parameters(landcover, soil_type, parameter[27], p_soil);
                p_soil->r_drainage = parameter[26];
                Init_Soil_Status(p_soil, st, tem, sw, snowdepth); // LHE

                //  初始化中间变量数组
                for (i=0;i<=40;i++)   var_o[i] = 0;
                for (i=3;i<=8;i++)   var_o[i] = tem;

                for(i=9;i<=14;i++) var_o[i] = p_soil->temp_soil_p[i-9];
                for(i=21;i<=26;i++) var_o[i] = p_soil->thetam_prev[i-21];
                for(i=27;i<=32;i++) var_o[i] = p_soil->ice_ratio[i-27];

            }
            else   //  对于其他时间步长，从临时变量数组分配
                for (i=0;i<=40;i++) var_o[i] = v2last[i];

            /***** 计算天顶角 *****/
            s_coszs(jday,rstep,lat,lon,&CosZs);  //半小时//jday日 rstep 小时
            /****************************************在小时循环内查找当前Vcmax*************************/
            double current_vcmax_value = get_current_vcmax(jday, rstep+1, param_id);

            if (current_vcmax_value > 0) {
                use_external_vcmax = 1;
                meteo->current_vcmax = current_vcmax_value;
            }
//            else {
//                use_external_vcmax = 0;
//                meteo->current_vcmax = parameter[36]; // 使用默认Vcmax
//            }
            /****************************************************************************************/
            /***** 开始模拟模块 *****/
            //printf("%d, %d, %f\n", jday, rstep, p_soil->thetam_prev[0]); // 过程中检查
            inter_prg(jday,rstep,lai,clumping,parameter,meteo,CosZs,var_o,var_n,p_soil,mid_res,CO2_air, use_external_vcmax);
            //printf("%d, %d, %f, %f\n", jday, rstep, p_soil->thetam_prev[0], p_soil->f_soilwater); // 过程中检查

            // 将更新的变量数组存储在临时数组中
            for (i=0;i<=40;i++)  v2last[i]=var_n[i];

            /***** 保存输出数据 *****/
            // 小时输出
            outp[1]=mid_res->GPP;
            outp[2]=mid_res->vcmax;
            outp[3]=mid_res->Evap;

//            fprintf(outp_ptr,"%d %d %f %f %f %f %f\n", jday, rstep + 1,
//                    mid_res->Gs_o_sunlit,mid_res->Gs_o_shaded,mid_res->GPP,mid_res->j_photon,meteo->my_j
//            );
            if(rstep +1 == 14){
                fprintf(outp_ptr,"%d %d %f %f %f %f\n", jday, rstep + 1,mid_res->GPP,mid_res->vcmax,mid_res->j_photon,meteo->current_vcmax);

            }
//            mid_res->ac_o_shaded,mid_res->ac_o_sunlit,mid_res->ac_u_shaded,mid_res->ac_u_sunlit,mid_res->wc,mid_res->wj
//            fprintf(outp_ptr,"%d %d %f %f %f\n", jday, rstep + 1,mid_res->gpp_o_sunlit,mid_res->gpp_o_shaded,mid_res->GPP
//            fprintf(outp_ptr,"%d %d %f %f \n", jday, rstep + 1,
//                    mid_res->GPP,meteo->my_j
//            );
// mid_res->lai_o_sunlit, mid_res->lai_o_shaded,
//                        mid_res->gpp_o_sunlit,mid_res->gpp_o_shaded, mid_res->gpp_u_sunlit, mid_res->gpp_u_shaded,
            // Sum of output
            total[1]=total[1]+outp[1];
            total[2]=total[2]+outp[2];
            total[3]=total[3]+outp[3];

        }// 结束小时循环
    }// 结束日循环
    // 关闭输出文件a
    fclose(outp_ptr);

    // 释放内存
    free(meteo);
    free(mid_res);
    free(p_soil);
    //************************** 在程序结束时释放内存*********************/
    if (vcmax_table != NULL) {
        free(vcmax_table);
    }
    //************************** ********************************/
    return 0;

}
